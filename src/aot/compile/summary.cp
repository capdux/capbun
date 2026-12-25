// Source: bun-v1.5.0 src/aot/compile/summary.rs | Eco: decouple

import paths from "./paths.cp";

pub const EntryPointPaths = paths.EntryPointPaths;
pub const FolderPaths = paths.FolderPaths;
pub const FollowedName = paths.FollowedName;
pub const FileId = u32;
pub const Atom = u32;

pub enum ProjectId { Application, Runtime }
pub enum EntryPointKind { Main, Additional, LoadedByTestRunner, Guessed }
pub enum SourceKind { Program, Data, TypesOnly, Runtime }
pub enum Loader { Js, Jsx, Ts, Tsx, Json, Css, Text, File, Other }
pub enum ModuleRequestKind { Import, Require }
pub enum ModuleOrigin { Program, Dependency, Runtime }

pub enum FileOrigin {
    DependencySource,
    DependencyJavaScript,
    Declarations,
    Runtime,
    NoFile,
    ProgramSource,
    TestedSource,
    ProgramJavaScript,
    EvaluatedText,
}

pub enum ImportSiteKind {
    RequireResolve,
    Require,
    ImportMetaResolve,
    ImportCall,
    Other,
}

pub union(enum) ResolvedFrom {
    File: []const u8,
    PathFromOwnFolder: []const u8,
}

pub struct EntryPointInfo {
    file: FileId,
    kind: EntryPointKind,
}

pub struct NameOfLoad {
    asked_in: FileId,
    leads_to: FileId,
    name: []const u8,
    kind: ModuleRequestKind,
}

pub struct FileEntryPathPair {
    file: FileId,
    paths: EntryPointPaths,

    ~init() {
        _.paths.~init();
    }
}

pub struct FileInfo {
    file: FileId,
    kind: SourceKind,
    file_name: []const u8,
    public_path: []const u8,
    diagnostic_path: []const u8,
    text: []const u8,
    loader: Loader,
    query: []const u8,
    has_plugin_module: bool,
    has_type_import: bool,
    is_compiled: bool,
    is_from_external_library: bool,
    file_origin: FileOrigin,
}

pub struct SpelledImport {
    site: ImportSiteKind,
    spelling: []const u8,
    target: FileId,
    resolved_from: ResolvedFrom?,
    is_late_require: bool,
    is_multi_arg_resolve: bool,
}

pub struct ProgramFile {
    project: ProjectId,
    file: FileId,
}

pub struct ModuleSource {
    path: std.array_list.Managed(u8),
    path_on_disk: (std.array_list.Managed(u8))?,
    text: std.array_list.Managed(u8),
    origin: ModuleOrigin,
    package_name: (std.array_list.Managed(u8))?,
    has_erased_types: bool,
    function_source_start: usize,
    function_source_end: usize,

    ~init() {
        _.path.deinit();
        if (*p := _.path_on_disk) p.deinit();
        _.text.deinit();
        if (*n := _.package_name) n.deinit();
    }
}

pub struct SourceTextsResult {
    sources: std.array_list.Managed(ModuleSource?),
    function_sources: std.array_list.Managed(u8),

    ~init() {
        for (*s of _.sources.items) {
            if (*src := s.*) src.~init();
        }
        _.sources.deinit();
        _.function_sources.deinit();
    }
}

pub struct OriginAndPackage {
    origin: ModuleOrigin,
    package_name: ([]const u8)?,
}

fn is_host_path(path: []const u8): bool {
    return std.mem.startsWith(u8, path, "/$bun/");
}

fn is_code_loader(loader: Loader): bool {
    return loader == .Js || loader == .Jsx || loader == .Ts || loader == .Tsx;
}

fn is_sep(b: u8): bool {
    return b == '/' || b == '\\';
}

pub fn folder_of(path: []const u8): []const u8 {
    let i: usize = path.len;
    while (i > 0) {
        i -= 1;
        if (is_sep(path[i])) return path[0..i];
    }
    return "";
}

fn copy_bytes(allocator: std.mem.Allocator, bytes: []const u8): (std.array_list.Managed(u8))! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(bytes)?;
    return out;
}

fn contains_file_id(sorted: []const FileId, target: FileId): bool {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted[mid] == target) return true;
        if (sorted[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}

pub fn collect_entry_point_paths(
    allocator: std.mem.Allocator,
    entry_points: []const EntryPointInfo,
    files: []const FileInfo,
    left_out: []const FileId,
): (std.array_list.Managed(EntryPointPaths))! {
    let out = std.array_list.Managed(EntryPointPaths).init(allocator);
    errdefer {
        for (*ep of out.items) ep.~init();
        out.deinit();
    }
    for (ep of entry_points) {
        if (ep.kind == .Guessed || contains_file_id(left_out, ep.file)) continue;
        const info = files[ep.file];
        let pub_path = copy_bytes(allocator, info.public_path)?;
        errdefer pub_path.deinit();
        const src_slice = if (is_host_path(info.file_name)) info.public_path else info.file_name;
        let src_path = copy_bytes(allocator, src_slice)?;
        out.append(EntryPointPaths{ public_path: move pub_path, source_path: move src_path })?;
    }
    return out;
}

pub fn collect_program_file_paths(
    allocator: std.mem.Allocator,
    files: []const FileInfo,
): (std.array_list.Managed(FileEntryPathPair))! {
    let out = std.array_list.Managed(FileEntryPathPair).init(allocator);
    errdefer {
        for (*item of out.items) item.~init();
        out.deinit();
    }
    for (info of files) {
        if (!info.is_compiled) continue;
        if (info.kind != .Program && info.kind != .Data) continue;
        if (is_host_path(info.file_name)) continue;
        let pub_path = copy_bytes(allocator, info.public_path)?;
        errdefer pub_path.deinit();
        let src_path = copy_bytes(allocator, info.file_name)?;
        out.append(FileEntryPathPair{
            file: info.file,
            paths: EntryPointPaths{ public_path: move pub_path, source_path: move src_path },
        })?;
    }
    return out;
}

pub fn encode_forms(
    allocator: std.mem.Allocator,
    files: []const FileInfo,
): (std.array_list.Managed(u8))! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    for (info of files) {
        if (!info.is_compiled) continue;
        if (is_code_loader(info.loader) && info.kind == .Program && !info.has_plugin_module && info.has_type_import) {
            out.appendSlice(info.public_path)?;
            out.append(0)?;
            out.appendSlice(info.file_name)?;
            out.append(0)?;
            out.appendSlice(info.query)?;
            out.append(0)?;
        } else if (info.query.len > 0) {
            out.appendSlice(info.public_path)?;
            out.append('?')?;
            out.appendSlice(info.query)?;
            out.append(0)?;
        }
    }
    return out;
}

pub fn list_folders(
    allocator: std.mem.Allocator,
    path_of_file: []const u8,
): (std.array_list.Managed([]const u8))! {
    let folders = std.array_list.Managed([]const u8).init(allocator);
    errdefer folders.deinit();
    let it = std.mem.splitScalar(u8, path_of_file, '/');
    while (part := it.next()) {
        if (part.len == 0) {
            if (folders.items.len == 0) folders.append(part)?;
        } else if (std.mem.eql(u8, part, ".")) {
            continue;
        } else if (std.mem.eql(u8, part, "..")) {
            if (folders.items.len > 1) {
                * = folders.pop();
            } else {
                folders.append(part)?;
            }
        } else {
            folders.append(part)?;
        }
    }
    if (folders.items.len > 0) { * = folders.pop(); }
    return folders;
}

pub fn find_public_folder(
    allocator: std.mem.Allocator,
    looked_from: []const u8,
    found: []const u8,
    found_public: []const u8,
): ((std.array_list.Managed(u8))?)! {
    let from_dirs = list_folders(allocator, looked_from)?;
    defer from_dirs.deinit();
    let found_dirs = list_folders(allocator, found)?;
    defer found_dirs.deinit();
    let public_dirs = list_folders(allocator, found_public)?;
    defer public_dirs.deinit();

    let shared: usize = 0;
    while (shared < from_dirs.items.len && shared < found_dirs.items.len) : (shared += 1) {
        if (!std.mem.eql(u8, from_dirs.items[shared], found_dirs.items[shared])) break;
    }
    let idx: usize = found_dirs.items.len;
    while (idx > shared) {
        idx -= 1;
        const popped = public_dirs.pop() ?? return null;
        if (!std.mem.eql(u8, popped, found_dirs.items[idx])) return null;
    }
    public_dirs.appendSlice(from_dirs.items[shared..])?;
    let joined = std.array_list.Managed(u8).init(allocator);
    errdefer joined.deinit();
    let pi: usize = 0;
    while (pi < public_dirs.items.len) : (pi += 1) {
        if (pi > 0) joined.append('/')?;
        joined.appendSlice(public_dirs.items[pi])?;
    }
    return joined;
}

pub fn find_folder_looked_from(
    allocator: std.mem.Allocator,
    files: []const FileInfo,
    file: FileId,
    resolved_from: ResolvedFrom?,
    found: FileId,
): ((std.array_list.Managed(u8))?)! {
    const own_name = files[file].file_name;
    let looked = std.array_list.Managed(u8).init(allocator);
    defer looked.deinit();
    if (rf := resolved_from) {
        switch (rf) {
            .File => |p| looked.appendSlice(p)?,
            .PathFromOwnFolder => |p| {
                const end = std.mem.lastIndexOfScalar(u8, own_name, '/') ?? 0;
                looked.appendSlice(own_name[0..end])?;
                if (p.len > 0) {
                    looked.append('/')?;
                    looked.appendSlice(p)?;
                    if (p[p.len - 1] == '/') looked.appendSlice("noop.js")?;
                }
            },
        }
    } else {
        looked.appendSlice(own_name)?;
    }
    if (res := find_public_folder(allocator, looked.items, own_name, files[file].public_path)?) {
        return res;
    }
    return find_public_folder(allocator, looked.items, files[found].file_name, files[found].public_path)?;
}

pub fn path_of_file_itself(info: FileInfo): []const u8 {
    if (std.mem.indexOfScalar(u8, info.file_name, '?') != null) return info.public_path;
    if (q := std.mem.indexOfScalar(u8, info.public_path, '?')) return info.public_path[0..q];
    return info.public_path;
}

fn followed_less(_: void, a: FollowedName, b: FollowedName): bool {
    return std.mem.order(u8, a.folder_and_name_as_written.items, b.folder_and_name_as_written.items) == .lt;
}

pub fn collect_names_followed(
    allocator: std.mem.Allocator,
    files: []const FileInfo,
    spelled_per_file: []const []const SpelledImport,
    of_loads: []const NameOfLoad,
    left_out: []const FileId,
): (std.array_list.Managed(FollowedName))! {
    let names = std.array_list.Managed(FollowedName).init(allocator);
    errdefer {
        for (*n of names.items) n.~init();
        names.deinit();
    }
    let fi: usize = 0;
    while (fi < spelled_per_file.len) : (fi += 1) {
        for (sp of spelled_per_file[fi]) {
            if (sp.site == .Require && sp.is_late_require) continue;
            if (sp.site == .ImportMetaResolve && sp.is_multi_arg_resolve) continue;
            if (contains_file_id(left_out, sp.target)) continue;
            let folder_opt = find_folder_looked_from(allocator, files, @intCast(fi), sp.resolved_from, sp.target)?;
            if (*folder := folder_opt) {
                defer folder.deinit();
                const is_req = sp.site != .ImportCall && sp.site != .ImportMetaResolve;
                const p = if (sp.site == .RequireResolve) path_of_file_itself(files[sp.target]) else files[sp.target].public_path;
                let key = std.array_list.Managed(u8).init(allocator);
                errdefer key.deinit();
                key.appendSlice(folder.items)?;
                key.appendSlice("//")?;
                key.appendSlice(sp.spelling)?;
                let req_path: (std.array_list.Managed(u8))? = null;
                let imp_path: (std.array_list.Managed(u8))? = null;
                if (is_req) { req_path = copy_bytes(allocator, p)?; } else { imp_path = copy_bytes(allocator, p)?; }
                names.append(FollowedName{
                    folder_and_name_as_written: move key,
                    public_path_for_require: move req_path,
                    public_path_for_import: move imp_path,
                })?;
            }
        }
    }
    for (load of of_loads) {
        if (contains_file_id(left_out, load.asked_in) || contains_file_id(left_out, load.leads_to)) continue;
        let dirs = list_folders(allocator, files[load.asked_in].public_path)?;
        defer dirs.deinit();
        let key = std.array_list.Managed(u8).init(allocator);
        errdefer key.deinit();
        let di: usize = 0;
        while (di < dirs.items.len) : (di += 1) {
            if (di > 0) key.append('/')?;
            key.appendSlice(dirs.items[di])?;
        }
        key.appendSlice("//")?;
        key.appendSlice(load.name)?;
        let req_path: (std.array_list.Managed(u8))? = null;
        let imp_path: (std.array_list.Managed(u8))? = null;
        const target_pub = files[load.leads_to].public_path;
        if (load.kind == .Require) { req_path = copy_bytes(allocator, target_pub)?; }
        if (load.kind == .Import) { imp_path = copy_bytes(allocator, target_pub)?; }
        names.append(FollowedName{
            folder_and_name_as_written: move key,
            public_path_for_require: move req_path,
            public_path_for_import: move imp_path,
        })?;
    }
    const empty_ctx: void = undefined;
    std.mem.sort(FollowedName, names.items, empty_ctx, followed_less);
    let write_i: usize = 0;
    let read_i: usize = 0;
    while (read_i < names.items.len) : (read_i += 1) {
        if (write_i > 0 && std.mem.eql(
            u8,
            names.items[write_i - 1].folder_and_name_as_written.items,
            names.items[read_i].folder_and_name_as_written.items,
        )) {
            if (names.items[write_i - 1].public_path_for_require == null) {
                names.items[write_i - 1].public_path_for_require = names.items[read_i].public_path_for_require;
                names.items[read_i].public_path_for_require = null;
            }
            if (names.items[write_i - 1].public_path_for_import == null) {
                names.items[write_i - 1].public_path_for_import = names.items[read_i].public_path_for_import;
                names.items[read_i].public_path_for_import = null;
            }
            names.items[read_i].~init();
        } else {
            if (write_i != read_i) names.items[write_i] = names.items[read_i];
            write_i += 1;
        }
    }
    names.items.len = write_i;
    return names;
}

pub struct FolderSlicePair {
    public_path: []const u8,
    source_path: []const u8,
}

fn folder_pair_less(_: void, a: FolderSlicePair, b: FolderSlicePair): bool {
    const ord = std.mem.order(u8, a.public_path, b.public_path);
    if (ord != .eq) return ord == .lt;
    return std.mem.order(u8, a.source_path, b.source_path) == .lt;
}

pub fn collect_folder_paths(
    allocator: std.mem.Allocator,
    files: []const FileInfo,
    left_out: []const FileId,
): (std.array_list.Managed(FolderPaths))! {
    let raw = std.array_list.Managed(FolderSlicePair).init(allocator);
    defer raw.deinit();
    for (info of files) {
        if (!info.is_compiled || contains_file_id(left_out, info.file)) continue;
        raw.append(FolderSlicePair{
            public_path: folder_of(info.public_path),
            source_path: folder_of(info.file_name),
        })?;
    }
    const empty_ctx: void = undefined;
    std.mem.sort(FolderSlicePair, raw.items, empty_ctx, folder_pair_less);
    let out = std.array_list.Managed(FolderPaths).init(allocator);
    errdefer {
        for (*f of out.items) f.~init();
        out.deinit();
    }
    let i: usize = 0;
    while (i < raw.items.len) : (i += 1) {
        if (i > 0
            && std.mem.eql(u8, raw.items[i - 1].public_path, raw.items[i].public_path)
            && std.mem.eql(u8, raw.items[i - 1].source_path, raw.items[i].source_path))
        {
            continue;
        }
        let pub_p = copy_bytes(allocator, raw.items[i].public_path)?;
        errdefer pub_p.deinit();
        let src_p = copy_bytes(allocator, raw.items[i].source_path)?;
        out.append(FolderPaths{ public_path: move pub_p, source_path: move src_p })?;
    }
    return out;
}

pub fn has_many_function_sources(files: []const FileInfo, has_erased: []const bool): bool {
    const FEW: usize = 64 << 20;
    let total: usize = 0;
    let i: usize = 0;
    while (i < files.len && i < has_erased.len) : (i += 1) {
        if (has_erased[i]) total += files[i].text.len;
    }
    return total > FEW;
}

pub fn find_module_origin(project: ProjectId, info: FileInfo): ModuleOrigin {
    if (project == .Runtime) return .Runtime;
    return switch (info.file_origin) {
        .DependencySource, .DependencyJavaScript => .Dependency,
        .Declarations => if (info.is_from_external_library) .Dependency else .Program,
        .Runtime => .Runtime,
        .NoFile, .ProgramSource, .TestedSource, .ProgramJavaScript, .EvaluatedText => .Program,
    };
}

pub fn find_origin_and_package(
    project: ProjectId,
    info: FileInfo,
    package_name: ([]const u8)?,
    is_loose_in_node_modules: bool,
    is_installed_apart: bool,
): OriginAndPackage {
    const origin = find_module_origin(project, info);
    if (origin == .Runtime) return OriginAndPackage{ origin: .Runtime, package_name: null };
    const is_in_pkg = switch (origin) {
        .Dependency => package_name != null || is_loose_in_node_modules,
        else => package_name != null && is_installed_apart,
    };
    if (is_in_pkg) return OriginAndPackage{ origin: .Dependency, package_name: package_name };
    return OriginAndPackage{ origin: .Program, package_name: null };
}

pub fn collect_source_texts(
    allocator: std.mem.Allocator,
    files: []const FileInfo,
    has_erased: []const bool,
    module_files: []const ProgramFile?,
    runs_tests: bool,
): SourceTextsResult! {
    let sources = std.array_list.Managed(ModuleSource?).init(allocator);
    errdefer {
        for (*s of sources.items) {
            if (*src := s.*) src.~init();
        }
        sources.deinit();
    }
    let fn_sources = std.array_list.Managed(u8).init(allocator);
    errdefer fn_sources.deinit();
    const holds_fn = runs_tests && has_many_function_sources(files, has_erased);
    for (mf_opt of module_files) {
        if (mf := mf_opt) {
            const info = files[mf.file];
            if (!info.is_compiled) {
                sources.append(null)?;
                continue;
            }
            const erased = mf.file < has_erased.len && has_erased[mf.file];
            const origin = find_module_origin(mf.project, info);
            let path_copy = copy_bytes(allocator, info.diagnostic_path)?;
            errdefer path_copy.deinit();
            let text_copy = copy_bytes(allocator, info.text)?;
            errdefer text_copy.deinit();
            let start: usize = 0;
            let end: usize = 0;
            if (holds_fn && erased) {
                start = fn_sources.items.len;
                fn_sources.appendSlice(info.text)?;
                end = fn_sources.items.len;
            }
            sources.append(ModuleSource{
                path: move path_copy,
                path_on_disk: null,
                text: move text_copy,
                origin: origin,
                package_name: null,
                has_erased_types: erased,
                function_source_start: start,
                function_source_end: end,
            })?;
        } else {
            sources.append(null)?;
        }
    }
    return SourceTextsResult{ sources: move sources, function_sources: move fn_sources };
}
