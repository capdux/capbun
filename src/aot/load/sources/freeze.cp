// Source: bun-v1.5.0 src/aot/load/sources/freeze.rs | Eco: decouple

pub type FileId = u32;
pub type RuntimeModule = u16;
pub type Loader = u8;
pub type HostLoader = u8;

pub const BY_NAME: HostLoader = 0;
pub const FILES_FROZEN_IN_A_RUN: usize = 64;

pub enum ProjectId: u8 { Application, Runtime }
pub enum Stage: u8 { Load, Compile, Emit }

pub enum SourceKind { Program, Data, RuntimeModule: RuntimeModule, RuntimeFunctions, TypesOnly }
pub enum EntryPointKind: u8 { Main, Additional, LoadedByTestRunner, HostLoadedModule, ImportedModule, Library }
pub enum FoundBecause: u8 { Written, NamedByData, StartsProcess, MayStartWorker, PassedForParameter, WrittenInArm }
pub enum ImportSiteKind: u8 { Other, ImportByTestRunner, RequireByTestRunner }
pub enum CodeAnswer { None, File: FileId, HostModule: u16, ComputedFiles: []const FileId, ComputedAll }

pub struct EntryPoint { file: FileId, kind: EntryPointKind }
pub struct RuntimeModuleFile { module: RuntimeModule, file: FileId }
pub struct FoundEntryPoint { name: []const u8, because: FoundBecause, only_matches_pattern: bool }
pub struct ModulePaths { public_path: []const u8, display_path: []const u8 }
pub struct FileWithQuery { file: []const u8, query: []const u8 }
pub struct PluginModuleName { namespace: []const u8, path: []const u8 }

pub struct InternalFailure { stage: Stage, message: std.array_list.Managed(u8), ~init() { _.message.deinit(); } }
pub struct DiagnosticEntry { file: FileId, message: std.array_list.Managed(u8), ~init() { _.message.deinit(); } }

pub struct DiagnosticBuffer {
    items: std.array_list.Managed(DiagnosticEntry),
    static fn init(allocator: std.mem.Allocator): DiagnosticBuffer {
        return DiagnosticBuffer{ items: std.array_list.Managed(DiagnosticEntry).init(allocator) };
    }
    ~init() { for (*d of _.items.items) d.~init(); _.items.deinit(); }
    fn push(*_, move entry: DiagnosticEntry)! { _.items.append(move entry)?; }
    fn append_from(*_, other: *DiagnosticBuffer)! {
        for (item of other.items.items) _.items.append(item)?;
        other.items.items.len = 0;
    }
}

pub struct ParsedSource {
    kind: SourceKind, loader: Loader, plugin_module: PluginModuleName?, file_with_query: FileWithQuery?,
    has_web_assembly: bool = false, depends_on_more_than_source: bool = false, byte_count: usize = 0,
    manual_mocks: []const []const u8 = [], diagnostics: []const []const u8 = [],
}

pub struct ImportSite { kind: ImportSiteKind }
pub struct CompiledModule {
    loader: HostLoader, host_module: u16?, import_sites: []const ImportSite,
    code_answers: []const CodeAnswer, implied_answers: []const CodeAnswer,
}
pub struct ModuleEntry {
    file_name: []const u8, canonical_path: []const u8, is_lib: bool,
    compiled: CompiledModule?, payload: (*const ParsedSource)?,
}
pub struct FilesView {
    modules: []const ModuleEntry, compiled_files: []const FileId, entry_points: []const FileId,
    fn module(file: FileId): ModuleEntry { return _.modules[file]; }
    fn compiled(file: FileId): CompiledModule? { return _.modules[file].compiled; }
    fn parsed_source(file: FileId): (*const ParsedSource)? { return _.modules[file].payload; }
    fn is_linkable(file: FileId): bool { return _.modules[file].compiled != null; }
}

pub struct PathOptions { root_directory: []const u8, module_prefix: []const u8, entry_point_names: []const []const u8 }
pub struct AotOptions { runs_in_place: bool = false, hides_names: bool = false }
pub struct LoadOptions { project_root: []const u8 }
pub struct FreezeOptions { aot: AotOptions, paths: PathOptions, load: LoadOptions }
pub struct FreezeInput {
    project: ProjectId, files: *const FilesView, options: *const FreezeOptions,
    host_loaded_modules: []const RuntimeModule, modules_named_at_run_time: []const RuntimeModule,
    found_entry_points: []const FoundEntryPoint, levels_above_root: usize?,
}

pub struct SourceEntry {
    kind: SourceKind, loader: Loader, byte_count: u64, depends_on_more_than_source: bool, is_second_form: bool,
    public_path: std.array_list.Managed(u8), display_path: std.array_list.Managed(u8), diagnostic_path: std.array_list.Managed(u8),
    ~init() { _.public_path.deinit(); _.display_path.deinit(); _.diagnostic_path.deinit(); }
}

pub struct FrozenSources {
    project: ProjectId,
    entries: std.array_list.Managed(SourceEntry),
    entry_points: std.array_list.Managed(EntryPoint),
    runtime_module_files: std.array_list.Managed(RuntimeModuleFile),
    modules_named_at_run_time: std.array_list.Managed(RuntimeModule),
    web_assembly_files: std.array_list.Managed(FileId),
    entry_points_found_by_computed_names: std.array_list.Managed(FileId),
    found_entry_point_count: usize,
    levels_above_root: usize,
    hides_source_paths: bool,
    diagnostics: DiagnosticBuffer,

    ~init() {
        for (*e of _.entries.items) e.~init();
        _.entries.deinit();
        _.entry_points.deinit();
        _.runtime_module_files.deinit();
        _.modules_named_at_run_time.deinit();
        _.web_assembly_files.deinit();
        _.entry_points_found_by_computed_names.deinit();
        _.diagnostics.~init();
    }

    fn public_path(file: FileId): []const u8 { return _.entries.items[file].public_path.items; }
    fn module_paths(file: FileId): ModulePaths {
        return ModulePaths{
            public_path: _.entries.items[file].public_path.items,
            display_path: _.entries.items[file].display_path.items,
        };
    }
}

pub fn count_levels_above(rel_path: []const u8): usize {
    let count: usize = 0;
    let rest = rel_path;
    while (std.mem.startsWith(u8, rest, "../")) {
        count += 1;
        rest = rest[3..];
    }
    if (std.mem.eql(u8, rest, "..")) count += 1;
    return count;
}

pub fn compute_relative_path(allocator: std.mem.Allocator, root: []const u8, target: []const u8): std.array_list.Managed(u8)? {
    if (root.len == 0 || target.len == 0 || root[0] != '/' || target[0] != '/') return null;
    let root_segs = std.array_list.Managed([]const u8).init(allocator);
    defer root_segs.deinit();
    let r_it = std.mem.splitScalar(u8, root, '/');
    while (s := r_it.next()) { if (s.len > 0) root_segs.append(s) catch return null; }

    let tgt_segs = std.array_list.Managed([]const u8).init(allocator);
    defer tgt_segs.deinit();
    let t_it = std.mem.splitScalar(u8, target, '/');
    while (s := t_it.next()) { if (s.len > 0) tgt_segs.append(s) catch return null; }

    let common: usize = 0;
    while (common < root_segs.items.len && common < tgt_segs.items.len
        && std.mem.eql(u8, root_segs.items[common], tgt_segs.items[common])) : (common += 1) {}

    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let up = root_segs.items.len - common;
    let i: usize = 0;
    while (i < up) : (i += 1) {
        if (out.items.len > 0) out.append('/') catch return null;
        out.appendSlice("..") catch return null;
    }
    let j = common;
    while (j < tgt_segs.items.len) : (j += 1) {
        if (out.items.len > 0) out.append('/') catch return null;
        out.appendSlice(tgt_segs.items[j]) catch return null;
    }
    return out;
}

pub fn find_level_above_root(allocator: std.mem.Allocator, files: *const FilesView, root_directory: []const u8, file: FileId): usize? {
    const source = files.parsed_source(file) ?? return null;
    const is_prog = switch (source.kind) { .Program, .Data => true, else => false };
    if (!is_prog || source.plugin_module != null) return null;
    const file_name = if (wq := source.file_with_query) wq.file else files.module(file).file_name;
    if (std.mem.startsWith(u8, file_name, root_directory)) {
        const rest = file_name[root_directory.len..];
        if (rest.len > 0 && rest[0] == '/') return null;
    }
    let rel = compute_relative_path(allocator, root_directory, file_name) ?? return null;
    defer rel.deinit();
    return count_levels_above(rel.items);
}

pub fn count_levels_above_root(allocator: std.mem.Allocator, files: *const FilesView, paths: *const PathOptions, extra_names: []const FoundEntryPoint): usize {
    let highest: usize = 0;
    for (file of files.compiled_files) {
        if (lvl := find_level_above_root(allocator, files, paths.root_directory, file)) {
            if (lvl > highest) highest = lvl;
        }
    }
    for (name of paths.entry_point_names) {
        const lvl = count_levels_above(name);
        if (lvl > highest) highest = lvl;
    }
    for (ep of extra_names) {
        const lvl = count_levels_above(ep.name);
        if (lvl > highest) highest = lvl;
    }
    return if (highest == 0) 0 else highest + 1;
}

pub fn runtime_module_of(kind: SourceKind): RuntimeModule? {
    switch (kind) {
        .RuntimeModule mod_id => return mod_id,
        else => return null,
    }
}

pub fn create_load_error(allocator: std.mem.Allocator, message: []const u8, file_name: []const u8): InternalFailure! {
    let msg_buf = std.array_list.Managed(u8).init(allocator);
    errdefer msg_buf.deinit();
    msg_buf.appendSlice(message)?;
    msg_buf.appendSlice(file_name)?;
    return InternalFailure{ stage: .Load, message: msg_buf };
}

pub fn are_all_different(allocator: std.mem.Allocator, paths: []const []const u8): bool! {
    let seen = std.StringHashMap(void).init(allocator);
    defer seen.deinit();
    for (p of paths) {
        const gop = seen.getOrPut(p)?;
        if (gop.found_existing) return false;
    }
    return true;
}

struct FrozenRun {
    entries: std.array_list.Managed(SourceEntry),
    diagnostics: DiagnosticBuffer,
    runtime_module_files: std.array_list.Managed(RuntimeModuleFile),
    web_assembly_files: std.array_list.Managed(FileId),

    static fn init(allocator: std.mem.Allocator): FrozenRun {
        return FrozenRun{
            entries: std.array_list.Managed(SourceEntry).init(allocator),
            diagnostics: DiagnosticBuffer.init(allocator),
            runtime_module_files: std.array_list.Managed(RuntimeModuleFile).init(allocator),
            web_assembly_files: std.array_list.Managed(FileId).init(allocator),
        };
    }

    ~init() {
        for (*e of _.entries.items) e.~init();
        _.entries.deinit();
        _.diagnostics.~init();
        _.runtime_module_files.deinit();
        _.web_assembly_files.deinit();
    }

    fn add_compiled_file(*_, allocator: std.mem.Allocator, file: FileId, src: *const ParsedSource)! {
        if (mod_id := runtime_module_of(src.kind)) {
            _.runtime_module_files.append(RuntimeModuleFile{ module: mod_id, file: file })?;
        }
        if (src.has_web_assembly) {
            _.web_assembly_files.append(file)?;
        }
        for (diag of src.diagnostics) {
            let msg = std.array_list.Managed(u8).init(allocator);
            errdefer msg.deinit();
            msg.appendSlice(diag)?;
            _.diagnostics.push(DiagnosticEntry{ file: file, message: msg })?;
        }
    }
}

fn freeze_file(allocator: std.mem.Allocator, input: *const FreezeInput, file: FileId, run: *FrozenRun): InternalFailure?! {
    const files = input.files;
    const mod = files.module(file);
    const compiled = files.compiled(file);
    const src = files.parsed_source(file);
    if (compiled != null && src == null) {
        return create_load_error(allocator, "no payload for ", mod.file_name)?;
    }
    const kind: SourceKind = if (s := src) s.kind else .TypesOnly;
    const loader: Loader = if (s := src) s.loader else 6;
    const file_name = if (s := src) (if (wq := s.file_with_query) wq.file else mod.file_name) else mod.file_name;

    let pub_path = std.array_list.Managed(u8).init(allocator);
    errdefer pub_path.deinit();
    if (!input.options.aot.runs_in_place && input.options.paths.module_prefix.len > 0) {
        pub_path.appendSlice(input.options.paths.module_prefix)?;
    }
    pub_path.appendSlice(file_name)?;

    let diag_path = std.array_list.Managed(u8).init(allocator);
    errdefer diag_path.deinit();
    diag_path.appendSlice(file_name)?;

    let disp_path = std.array_list.Managed(u8).init(allocator);
    errdefer disp_path.deinit();
    disp_path.appendSlice(pub_path.items)?;

    if (compiled != null) {
        if (s := src) run.add_compiled_file(allocator, file, s)?;
    }
    run.entries.append(SourceEntry{
        kind: kind,
        loader: loader,
        byte_count: if (s := src) @intCast(s.byte_count) else 0,
        depends_on_more_than_source: if (s := src) s.depends_on_more_than_source else false,
        is_second_form: false,
        public_path: pub_path,
        display_path: disp_path,
        diagnostic_path: diag_path,
    })?;
    return null;
}

fn find_entry_points_found_by_computed_names(allocator: std.mem.Allocator, input: *const FreezeInput): std.array_list.Managed(FileId)! {
    let out = std.array_list.Managed(FileId).init(allocator);
    errdefer out.deinit();
    if (input.project != .Application) return out;
    const eps = input.files.entry_points;
    const written_count = if (eps.len >= input.found_entry_points.len) eps.len - input.found_entry_points.len else 0;
    let i: usize = 0;
    while (i < input.found_entry_points.len && written_count + i < eps.len) : (i += 1) {
        const f = input.found_entry_points[i];
        const is_computed = f.only_matches_pattern || f.because == .NamedByData
            || f.because == .StartsProcess || f.because == .MayStartWorker
            || f.because == .PassedForParameter || f.because == .WrittenInArm;
        if (is_computed) out.append(eps[written_count + i])?;
    }
    return out;
}

fn collect_host_loaded_modules(allocator: std.mem.Allocator, input: *const FreezeInput, entries: []const SourceEntry): std.array_list.Managed(RuntimeModule)! {
    let modules = std.array_list.Managed(RuntimeModule).init(allocator);
    errdefer modules.deinit();
    modules.appendSlice(input.host_loaded_modules)?;
    for (file of input.files.compiled_files) {
        if (comp := input.files.compiled(file)) {
            for (ans of comp.implied_answers) {
                switch (ans) {
                    .File f => { if (m := runtime_module_of(entries[f].kind)) modules.append(m)?; },
                    .HostModule id => modules.append(id)?,
                    else => {},
                }
            }
        }
    }
    // insertion sort + dedup
    let i: usize = 1;
    while (i < modules.items.len) : (i += 1) {
        const key = modules.items[i];
        let j = i;
        while (j > 0 && modules.items[j - 1] > key) : (j -= 1) {
            modules.items[j] = modules.items[j - 1];
        }
        modules.items[j] = key;
    }
    let write_idx: usize = 0;
    for (m of modules.items) {
        if (write_idx == 0 || modules.items[write_idx - 1] != m) {
            modules.items[write_idx] = m;
            write_idx += 1;
        }
    }
    modules.items.len = write_idx;
    return modules;
}

fn collect_entry_points(allocator: std.mem.Allocator, input: *const FreezeInput, entries: []const SourceEntry): std.array_list.Managed(EntryPoint)! {
    let eps = std.array_list.Managed(EntryPoint).init(allocator);
    errdefer eps.deinit();
    if (input.project == .Application) {
        let named_files = std.AutoHashMap(FileId, void).init(allocator);
        defer named_files.deinit();
        let idx: usize = 0;
        for (file of input.files.entry_points) {
            const gop = named_files.getOrPut(file)?;
            if (!gop.found_existing) {
                const kind: EntryPointKind = if (idx == 0) .Main else .Additional;
                eps.append(EntryPoint{ file: file, kind: kind })?;
            }
            idx += 1;
        }
        for (file of input.files.compiled_files) {
            if (comp := input.files.compiled(file)) {
                let si: usize = 0;
                while (si < comp.import_sites.len && si < comp.code_answers.len) : (si += 1) {
                    const sk = comp.import_sites[si].kind;
                    if (sk != .ImportByTestRunner && sk != .RequireByTestRunner) continue;
                    switch (comp.code_answers[si]) {
                        .File named => {
                            const is_pd = switch (entries[named].kind) { .Program, .Data => true, else => false };
                            if (is_pd) {
                                const gop = named_files.getOrPut(named)?;
                                if (!gop.found_existing) eps.append(EntryPoint{ file: named, kind: .LoadedByTestRunner })?;
                            }
                        },
                        .ComputedFiles list => {
                            for (named of list) {
                                const is_pd = switch (entries[named].kind) { .Program, .Data => true, else => false };
                                if (is_pd) {
                                    const gop = named_files.getOrPut(named)?;
                                    if (!gop.found_existing) eps.append(EntryPoint{ file: named, kind: .LoadedByTestRunner })?;
                                }
                            }
                        },
                        .ComputedAll => {
                            for (named of input.files.compiled_files) {
                                const is_pd = switch (entries[named].kind) { .Program, .Data => true, else => false };
                                if (is_pd) {
                                    const gop = named_files.getOrPut(named)?;
                                    if (!gop.found_existing) eps.append(EntryPoint{ file: named, kind: .LoadedByTestRunner })?;
                                }
                            }
                        },
                        else => {},
                    }
                }
            }
        }
        let manual_mocks = std.StringHashMap(void).init(allocator);
        defer manual_mocks.deinit();
        for (file of input.files.compiled_files) {
            if (src := input.files.parsed_source(file)) {
                for (mock_path of src.manual_mocks) manual_mocks.put(mock_path, undefined)?;
            }
        }
        for (file of input.files.compiled_files) {
            const is_prog = switch (entries[file].kind) { .Program => true, else => false };
            if (is_prog && manual_mocks.contains(input.files.module(file).file_name)) {
                const gop = named_files.getOrPut(file)?;
                if (!gop.found_existing) eps.append(EntryPoint{ file: file, kind: .LoadedByTestRunner })?;
            }
        }
        return eps;
    }
    let host_mods = collect_host_loaded_modules(allocator, input, entries)?;
    defer host_mods.deinit();
    for (file of input.files.compiled_files) {
        switch (entries[file].kind) {
            .RuntimeModule mod_id => {
                let is_host = false;
                for (hm of host_mods.items) { if (hm == mod_id) { is_host = true; break; } }
                eps.append(EntryPoint{ file: file, kind: if (is_host) .HostLoadedModule else .ImportedModule })?;
            },
            .RuntimeFunctions => eps.append(EntryPoint{ file: file, kind: .Library })?,
            else => {},
        }
    }
    return eps;
}

pub fn freeze_sources(allocator: std.mem.Allocator, input: *const FreezeInput): FrozenSources! {
    const file_count = input.files.modules.len;
    const runs_in_place = input.options.aot.runs_in_place;
    let levels_above_root: usize = 0;
    if (input.project == .Application && !runs_in_place) {
        levels_above_root = input.levels_above_root
            ?? count_levels_above_root(allocator, input.files, &input.options.paths, input.found_entry_points);
    }
    let run = FrozenRun.init(allocator);
    run.entries.ensureTotalCapacity(file_count)?;
    let fi: u32 = 0;
    while (fi < file_count) : (fi += 1) {
        if (load_err := freeze_file(allocator, input, fi, *run)?) {
            * = load_err;
            return error.FreezeLoadError;
        }
    }
    let eps = collect_entry_points(allocator, input, run.entries.items)?;
    errdefer eps.deinit();
    let computed_eps = find_entry_points_found_by_computed_names(allocator, input)?;
    errdefer computed_eps.deinit();
    let runtime_named = std.array_list.Managed(RuntimeModule).init(allocator);
    errdefer runtime_named.deinit();
    runtime_named.appendSlice(input.modules_named_at_run_time)?;

    const out = FrozenSources{
        project: input.project,
        entries: run.entries,
        entry_points: eps,
        runtime_module_files: run.runtime_module_files,
        modules_named_at_run_time: runtime_named,
        web_assembly_files: run.web_assembly_files,
        entry_points_found_by_computed_names: computed_eps,
        found_entry_point_count: input.found_entry_points.len,
        levels_above_root: levels_above_root,
        hides_source_paths: input.options.aot.hides_names,
        diagnostics: run.diagnostics,
    };
    run.entries = std.array_list.Managed(SourceEntry).init(allocator);
    run.runtime_module_files = std.array_list.Managed(RuntimeModuleFile).init(allocator);
    run.web_assembly_files = std.array_list.Managed(FileId).init(allocator);
    run.diagnostics = DiagnosticBuffer.init(allocator);
    return out;
}
