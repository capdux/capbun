// Source: bun-v1.5.0 src/aot/modules/test_run_evictions.rs | Eco: decouple

pub enum ModuleKind: u8 {
    SourceText = 0,
    CommonJs = 1,
    Data = 2,
}

pub enum SourceKind: u8 {
    Program = 0,
    Data = 1,
    RuntimeModule = 2,
    RuntimeFunctions = 3,
    TypesOnly = 4,
}

pub enum EntryPointKind: u8 {
    Main = 0,
    Additional = 1,
    LoadedByTestRunner = 2,
    HostLoadedModule = 3,
    ImportedModule = 4,
    Library = 5,
}

pub enum ImportSiteKind: u8 {
    JsxRuntime = 0,
    JsxPackage = 1,
    Import = 2,
    ExportFrom = 3,
    ExportStar = 4,
    ImportEquals = 5,
    Require = 6,
    ImportMetaRequire = 7,
    RequireByTestRunner = 8,
    ImportCall = 9,
    ImportByTestRunner = 10,
    RequireResolve = 11,
    ImportMetaResolve = 12,
    GetBuiltinModule = 13,
    MockModule = 14,
}

pub struct FileId {
    id: u32,

    fn idx(): usize {
        return _.id as usize;
    }

    fn eql(other: FileId): bool {
        return _.id == other.id;
    }
}

pub enum ModuleRefTag: u8 {
    File = 0,
    Facade = 1,
    Check = 2,
    Inner = 3,
    Runtime = 4,
    External = 5,
}

pub struct ModuleRef {
    tag: ModuleRefTag,
    file: FileId,
    runtime_id: u16,
    specifier: []const u8,
    importer: FileId,
    has_type_attribute: bool,

    static fn fromFile(file: FileId): ModuleRef {
        return ModuleRef{ tag: .File, file: file, runtime_id: 0, specifier: "", importer: FileId{ id: 0 }, has_type_attribute: false };
    }
    static fn fromRuntime(runtime_id: u16): ModuleRef {
        return ModuleRef{ tag: .Runtime, file: FileId{ id: 0 }, runtime_id: runtime_id, specifier: "", importer: FileId{ id: 0 }, has_type_attribute: false };
    }
    static fn fromExternal(specifier: []const u8, importer: FileId, has_type_attribute: bool): ModuleRef {
        return ModuleRef{ tag: .External, file: FileId{ id: 0 }, runtime_id: 0, specifier: specifier, importer: importer, has_type_attribute: has_type_attribute };
    }

    fn eql(other: ModuleRef): bool {
        if (_.tag != other.tag) return false;
        return switch (_.tag) {
            .File, .Facade, .Check, .Inner => _.file.id == other.file.id,
            .Runtime => _.runtime_id == other.runtime_id,
            .External => _.importer.id == other.importer.id &&
                _.has_type_attribute == other.has_type_attribute &&
                std.mem.eql(u8, _.specifier, other.specifier),
        };
    }
}

pub enum ScannedSiteTag: u8 {
    Module = 0,
    Candidates = 1,
    AllModules = 2,
    Unresolved = 3,
    Erased = 4,
}

pub struct ScannedSite {
    tag: ScannedSiteTag,
    module: ModuleRef,
    cand_start: usize,
    cand_end: usize,
}

pub struct ImportSiteRecord {
    kind: ImportSiteKind,
    constant_specifier: ([]const u8)?,
    is_dead_expr: bool,
    has_factory_arg: bool,
}

pub struct FileScanRecord {
    kind: ModuleKind,
    requests: []const ModuleRef,
    candidates: []const ModuleRef,
    sites: []const ScannedSite,
    spelled_candidates: []const ModuleRef,
    left_to_loader_len: usize,
}

pub struct FileEntryRecord {
    file: FileId,
    file_name: []const u8,
    public_path: []const u8,
    source_kind: SourceKind,
    is_compiled: bool,
    is_replaced_in_text: bool,
    import_sites: []const ImportSiteRecord,
    scan: FileScanRecord?,
}

pub struct EntryPointRecord {
    file: FileId,
    kind: EntryPointKind,
}

pub struct TestRunLoads {
    why_every_file: []const FileId,
    files_taken_out: []const FileId,
    files_changed_on_disk: []const FileId,
    files_copied_under_queries: []const FileId,

    fn isAnyFileTakenOut(): bool {
        return _.files_taken_out.len > 0;
    }
}

pub struct EvictionInput {
    files: []const FileEntryRecord,
    compiled_files: []const FileId,
    entry_points: []const EntryPointRecord,
    raw_entry_points: []const FileId,
    written_entry_point_count: usize,
    preloads: []const FileId,
    test_files: []const FileId,
    loads: TestRunLoads,
    runs_in_several_realms: bool,
    entry_points_run_again: bool,
    runner_starts_entry_points: bool,
    mocks_any_module: bool,
    any_module_loads_again: bool,
}

pub struct FilePair {
    first: FileId,
    second: FileId,
}

pub struct FormEntry {
    base_path: []const u8,
    file: FileId,
}

pub enum NamedByCopiesTag: u8 {
    EveryFile = 0,
    Files = 1,
}

pub struct NamedByCopies {
    tag: NamedByCopiesTag,
    files: std.array_list.Managed(bool),

    static fn initEvery(allocator: std.mem.Allocator): NamedByCopies {
        return NamedByCopies{ tag: .EveryFile, files: std.array_list.Managed(bool).init(allocator) };
    }
    static fn initFiles(move list: std.array_list.Managed(bool)): NamedByCopies {
        return NamedByCopies{ tag: .Files, files: list };
    }
    ~init() { _.files.deinit(); }
    fn contains(module: ModuleRef): bool {
        if (_.tag == .EveryFile) return true;
        return isMarked(_.files.items, module);
    }
}

pub struct TestRunPlan {
    is_reloadable: std.array_list.Managed(bool),
    is_reloadable_commonjs: std.array_list.Managed(bool),
    may_be_evicted: std.array_list.Managed(bool),
    is_changed_on_disk_by_run: std.array_list.Managed(bool),
    exposed_runtime_modules: std.array_list.Managed(u16),
    named_by_copies: NamedByCopies,
    reloadable_esm_count: usize,
    reloadable_cjs_count: usize,

    static fn init(allocator: std.mem.Allocator): TestRunPlan {
        return TestRunPlan{
            is_reloadable: std.array_list.Managed(bool).init(allocator),
            is_reloadable_commonjs: std.array_list.Managed(bool).init(allocator),
            may_be_evicted: std.array_list.Managed(bool).init(allocator),
            is_changed_on_disk_by_run: std.array_list.Managed(bool).init(allocator),
            exposed_runtime_modules: std.array_list.Managed(u16).init(allocator),
            named_by_copies: NamedByCopies.initEvery(allocator),
            reloadable_esm_count: 0,
            reloadable_cjs_count: 0,
        };
    }
    ~init() {
        _.is_reloadable.deinit();
        _.is_reloadable_commonjs.deinit();
        _.may_be_evicted.deinit();
        _.is_changed_on_disk_by_run.deinit();
        _.exposed_runtime_modules.deinit();
        _.named_by_copies.~init();
    }
    fn exposeRuntimeModule(*_, runtime_id: u16)! {
        for (existing of _.exposed_runtime_modules.items) { if (existing == runtime_id) return; }
        _.exposed_runtime_modules.append(runtime_id)?;
    }
}

pub fn isMarked(set: []const bool, module: ModuleRef): bool {
    return switch (module.tag) {
        .File, .Facade, .Check => if (module.file.idx() < set.len) set[module.file.idx()] else false,
        .Inner, .Runtime, .External => false,
    };
}

pub fn isAmong(leaving: []const FileId, module: ModuleRef): bool {
    if (module.tag != .File) return false;
    let lo: usize = 0;
    let hi: usize = leaving.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (leaving[mid].id == module.file.id) return true;
        if (leaving[mid].id < module.file.id) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return false;
}

pub fn isInNodeModules(path: []const u8): bool {
    return std.mem.indexOf(u8, path, "/node_modules/") != null ||
        std.mem.indexOf(u8, path, "\\node_modules\\") != null;
}

fn containsFileId(items: []const FileId, target: FileId): bool {
    for (item of items) {
        if (item.id == target.id) return true;
    }
    return false;
}

fn containsModuleRef(items: []const ModuleRef, target: ModuleRef): bool {
    for (item of items) {
        if (item.eql(target)) return true;
    }
    return false;
}

fn sortAndDedupFileIds(list: *std.array_list.Managed(FileId)) {
    let items = list.items;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].id > key.id) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
    if (items.len <= 1) return;
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < items.len) : (read_idx += 1) {
        if (items[read_idx].id != items[write_idx - 1].id) {
            items[write_idx] = items[read_idx];
            write_idx += 1;
        }
    }
    list.items.len = write_idx;
}

fn sortAndDedupPairs(list: *std.array_list.Managed(FilePair)) {
    let items = list.items;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && (items[j - 1].first.id > key.first.id ||
            (items[j - 1].first.id == key.first.id && items[j - 1].second.id > key.second.id))) : (j -= 1)
        {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
    if (items.len <= 1) return;
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < items.len) : (read_idx += 1) {
        const prev = items[write_idx - 1];
        const cur = items[read_idx];
        if (cur.first.id != prev.first.id || cur.second.id != prev.second.id) {
            items[write_idx] = cur;
            write_idx += 1;
        }
    }
    list.items.len = write_idx;
}

fn findForms(allocator: std.mem.Allocator, input: EvictionInput): std.array_list.Managed(FormEntry)! {
    let forms = std.array_list.Managed(FormEntry).init(allocator);
    errdefer forms.deinit();
    for (fid of input.compiled_files) {
        const rec = input.files[fid.idx()];
        if (scan := rec.scan) {
            if (scan.kind != .Data) continue;
            if (mark := std.mem.lastIndexOfScalar(u8, rec.public_path, '?')) {
                forms.append(FormEntry{
                    base_path: rec.public_path[0..mark],
                    file: fid,
                })?;
            }
        }
    }
    return forms;
}

pub fn bindsImporterToModule(kind: ImportSiteKind): bool {
    return switch (kind) {
        .JsxRuntime, .JsxPackage, .Import, .ExportFrom, .ExportStar, .ImportEquals, .Require, .ImportMetaRequire => true,
        .RequireByTestRunner, .ImportCall, .ImportByTestRunner, .RequireResolve, .ImportMetaResolve, .GetBuiltinModule, .MockModule => false,
    };
}

fn isStatementImportKind(kind: ImportSiteKind): bool {
    return switch (kind) {
        .JsxRuntime, .JsxPackage, .Import, .ExportFrom, .ExportStar, .ImportEquals => true,
        else => false,
    };
}

fn findImportersByStatements(allocator: std.mem.Allocator, input: EvictionInput): std.array_list.Managed(FilePair)! {
    let importers = std.array_list.Managed(FilePair).init(allocator);
    errdefer importers.deinit();
    for (fid of input.compiled_files) {
        const rec = input.files[fid.idx()];
        if (scan := rec.scan) {
            const limit = @min(rec.import_sites.len, scan.sites.len);
            let i: usize = 0;
            while (i < limit) : (i += 1) {
                const site = rec.import_sites[i];
                const answer = scan.sites[i];
                if (answer.tag != .Module || answer.module.tag != .File) continue;
                if (isStatementImportKind(site.kind)) {
                    importers.append(FilePair{ first: answer.module.file, second: fid })?;
                }
            }
        }
    }
    return importers;
}

fn propagateAbove(
    allocator: std.mem.Allocator,
    count: usize,
    edges: []const std.array_list.Managed(FileId),
    seeds: []const FileId,
): std.array_list.Managed(bool)! {
    let found = std.array_list.Managed(bool).init(allocator);
    errdefer found.deinit();
    found.appendNTimes(false, count)?;
    let pending = std.array_list.Managed(FileId).init(allocator);
    defer pending.deinit();
    pending.appendSlice(seeds)?;
    while (pending.items.len > 0) {
        const cur = pending.pop().?;
        if (cur.idx() >= count || found.items[cur.idx()]) continue;
        found.items[cur.idx()] = true;
        pending.appendSlice(edges[cur.idx()].items)?;
    }
    return found;
}

pub fn findStatementCheckingFiles(
    allocator: std.mem.Allocator,
    input: EvictionInput,
): (std.array_list.Managed(bool)?)! {
    if (!input.runs_in_several_realms ||
        input.entry_points_run_again ||
        input.loads.isAnyFileTakenOut() ||
        input.loads.why_every_file.len == 0)
    {
        return null;
    }
    let count = input.files.len;
    let loaders = std.array_list.Managed(std.array_list.Managed(FileId)).init(allocator);
    let importers = std.array_list.Managed(std.array_list.Managed(FileId)).init(allocator);
    let loaded_by = std.array_list.Managed(std.array_list.Managed(FileId)).init(allocator);
    defer {
        for (*l of loaders.items) l.deinit();
        loaders.deinit();
        for (*im of importers.items) im.deinit();
        importers.deinit();
        for (*lb of loaded_by.items) lb.deinit();
        loaded_by.deinit();
    }
    let i: usize = 0;
    while (i < count) : (i += 1) {
        loaders.append(std.array_list.Managed(FileId).init(allocator))?;
        importers.append(std.array_list.Managed(FileId).init(allocator))?;
        loaded_by.append(std.array_list.Managed(FileId).init(allocator))?;
    }
    let lays_mocks = std.array_list.Managed(bool).init(allocator);
    defer lays_mocks.deinit();
    lays_mocks.appendNTimes(false, count)?;
    for (fid of input.compiled_files) {
        const rec = input.files[fid.idx()];
        if (scan := rec.scan) {
            for (req of scan.requests) {
                if (req.tag == .File || req.tag == .Facade) {
                    importers.items[req.file.idx()].append(fid)?;
                    loaders.items[req.file.idx()].append(fid)?;
                }
            }
            for (cand of scan.candidates) {
                if (cand.tag == .File || cand.tag == .Facade) loaders.items[cand.file.idx()].append(fid)?;
            }
            const limit = @min(rec.import_sites.len, scan.sites.len);
            let s: usize = 0;
            while (s < limit) : (s += 1) {
                if (rec.import_sites[s].kind == .MockModule) lays_mocks.items[fid.idx()] = true;
                const ans = scan.sites[s];
                if (ans.tag == .Module && (ans.module.tag == .File || ans.module.tag == .Facade)) loaders.items[ans.module.file.idx()].append(fid)?;
            }
        }
    }
    let reaches_creator = propagateAbove(allocator, count, loaders.items, input.loads.why_every_file)?;
    defer reaches_creator.deinit();
    for (preload of input.preloads) {
        if (preload.idx() < count && reaches_creator.items[preload.idx()]) return null;
    }
    let run_before = std.array_list.Managed(FileId).init(allocator);
    defer run_before.deinit();
    for (fid of input.compiled_files) {
        if (reaches_creator.items[fid.idx()]) {
            if (scan := input.files[fid.idx()].scan) {
                if (scan.kind == .CommonJs) run_before.append(fid)?;
            }
        }
    }
    let asks = propagateAbove(allocator, count, importers.items, run_before.items)?;
    errdefer asks.deinit();
    for (fid of input.compiled_files) {
        if (lays_mocks.items[fid.idx()] && reaches_creator.items[fid.idx()]) asks.items[fid.idx()] = true;
    }
    let loaded_idx: usize = 0;
    while (loaded_idx < count) : (loaded_idx += 1) {
        for (ldr of loaders.items[loaded_idx].items) loaded_by.items[ldr.idx()].append(FileId{ id: loaded_idx as u32 })?;
    }
    let asking_eps = std.array_list.Managed(FileId).init(allocator);
    defer asking_eps.deinit();
    for (ep of input.raw_entry_points) {
        if (ep.idx() < count && asks.items[ep.idx()]) asking_eps.append(ep)?;
    }
    let beside = propagateAbove(allocator, count, loaded_by.items, asking_eps.items)?;
    defer beside.deinit();
    let k: usize = 0;
    while (k < count) : (k += 1) {
        if (beside.items[k]) asks.items[k] = true;
    }
    return asks;
}

pub fn findEsPackagesThatMocksName(
    allocator: std.mem.Allocator,
    input: EvictionInput,
): std.array_list.Managed(ModuleRef)! {
    let result = std.array_list.Managed(ModuleRef).init(allocator);
    errdefer result.deinit();
    if (!input.runner_starts_entry_points) return result;

    let found = std.array_list.Managed(FileId).init(allocator);
    defer found.deinit();
    for (fid of input.compiled_files) {
        const rec = input.files[fid.idx()];
        if (scan := rec.scan) {
            const limit = @min(rec.import_sites.len, scan.sites.len);
            let i: usize = 0;
            while (i < limit) : (i += 1) {
                const site = rec.import_sites[i];
                const ans = scan.sites[i];
                if (site.kind != .MockModule) continue;
                if (ans.tag != .Module || ans.module.tag != .File) continue;
                const named = ans.module.file;
                const named_rec = input.files[named.idx()];
                if (named_scan := named_rec.scan) {
                    if (named_scan.kind == .SourceText && isInNodeModules(named_rec.file_name)) {
                        found.append(named)?;
                    }
                }
            }
        }
    }
    sortAndDedupFileIds(&found);
    for (fid of found.items) {
        result.append(ModuleRef.fromFile(fid))?;
    }
    return result;
}

pub fn findModulesNamedByMocks(
    allocator: std.mem.Allocator,
    input: EvictionInput,
): (std.array_list.Managed(ModuleRef)?)! {
    let named = std.array_list.Managed(ModuleRef).init(allocator);
    errdefer named.deinit();

    for (fid of input.compiled_files) {
        const rec = input.files[fid.idx()];
        if (rec.is_replaced_in_text) {
            const mref = ModuleRef.fromFile(fid);
            if (!containsModuleRef(named.items, mref)) {
                named.append(mref)?;
            }
        }
        if (scan := rec.scan) {
            const limit = @min(rec.import_sites.len, scan.sites.len);
            let i: usize = 0;
            while (i < limit) : (i += 1) {
                const site = rec.import_sites[i];
                if (site.kind != .MockModule || site.is_dead_expr) continue;
                const ans = scan.sites[i];
                switch (ans.tag) {
                    .Module => {
                        if (!containsModuleRef(named.items, ans.module)) {
                            named.append(ans.module)?;
                        }
                    },
                    .Candidates => {
                        let c = ans.cand_start;
                        while (c < ans.cand_end && c < scan.spelled_candidates.len) : (c += 1) {
                            const cm = scan.spelled_candidates[c];
                            if (!containsModuleRef(named.items, cm)) {
                                named.append(cm)?;
                            }
                        }
                    },
                    .AllModules => {
                        named.deinit();
                        return null;
                    },
                    .Unresolved, .Erased => {},
                }
            }
        }
    }
    return named;
}

pub fn absentModuleKey(
    allocator: std.mem.Allocator,
    file_name: []const u8,
    specifier: []const u8,
): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    if (specifier.len == 0) return out;
    const is_abs = specifier[0] == '/' || (specifier.len >= 2 && specifier[1] == ':');
    const is_rel = specifier[0] == '.';
    if (is_abs || !is_rel) {
        out.appendSlice(specifier)?;
        return out;
    }

    let parts = std.array_list.Managed([]const u8).init(allocator);
    defer parts.deinit();
    let start: usize = 0;
    let i: usize = 0;
    while (i <= file_name.len) : (i += 1) {
        if (i == file_name.len || file_name[i] == '/' || file_name[i] == '\\') {
            parts.append(file_name[start..i])?;
            start = i + 1;
        }
    }
    if (parts.items.len > 0) * = parts.pop();

    start = 0;
    i = 0;
    while (i <= specifier.len) : (i += 1) {
        if (i == specifier.len || specifier[i] == '/' || specifier[i] == '\\') {
            const part = specifier[start..i];
            if (part.len == 0 || std.mem.eql(u8, part, ".")) {
                // skip
            } else if (std.mem.eql(u8, part, "..")) {
                if (parts.items.len > 0) * = parts.pop();
            } else {
                parts.append(part)?;
            }
            start = i + 1;
        }
    }

    let idx: usize = 0;
    for (p of parts.items) {
        if (idx > 0) out.append('/')?;
        out.appendSlice(p)?;
        idx += 1;
    }
    return out;
}

pub fn findAbsentModulesNamedByMocks(
    allocator: std.mem.Allocator,
    input: EvictionInput,
): std.array_list.Managed(ModuleRef)! {
    let absent = std.array_list.Managed(ModuleRef).init(allocator);
    errdefer absent.deinit();
    if (!input.runner_starts_entry_points) return absent;

    let named_keys = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
    defer {
        for (*k of named_keys.items) k.deinit();
        named_keys.deinit();
    }

    for (fid of input.compiled_files) {
        const rec = input.files[fid.idx()];
        if (scan := rec.scan) {
            const limit = @min(rec.import_sites.len, scan.sites.len);
            let i: usize = 0;
            while (i < limit) : (i += 1) {
                const site = rec.import_sites[i];
                const ans = scan.sites[i];
                if (site.kind != .MockModule || site.is_dead_expr) continue;
                const matches_ans = ans.tag == .Unresolved || ans.tag == .Erased ||
                    (ans.tag == .Module && ans.module.tag == .External);
                if (!matches_ans) continue;
                if (spec := site.constant_specifier) {
                    const key = absentModuleKey(allocator, rec.file_name, spec)?;
                    named_keys.append(key)?;
                }
            }
        }
    }
    if (named_keys.items.len == 0) return absent;

    for (fid of input.compiled_files) {
        const rec = input.files[fid.idx()];
        if (scan := rec.scan) {
            const limit = @min(rec.import_sites.len, scan.sites.len);
            let i: usize = 0;
            while (i < limit) : (i += 1) {
                const site = rec.import_sites[i];
                const ans = scan.sites[i];
                if (ans.tag != .Module || ans.module.tag != .External) continue;
                if (ans.module.has_type_attribute || !bindsImporterToModule(site.kind)) continue;
                if (containsModuleRef(absent.items, ans.module)) continue;
                let key = absentModuleKey(allocator, rec.file_name, ans.module.specifier)?;
                defer key.deinit();
                let hit = false;
                for (nk of named_keys.items) {
                    if (std.mem.eql(u8, nk.items, key.items)) {
                        hit = true;
                        break;
                    }
                }
                if (hit) absent.append(ans.module)?;
            }
        }
    }
    return absent;
}

pub fn findReloadableFiles(
    allocator: std.mem.Allocator,
    input: EvictionInput,
    absent: []const ModuleRef,
    test_files_that_ask_loader: []const FileId,
): std.array_list.Managed(bool)! {
    const count = input.files.len;
    let is_reloadable = std.array_list.Managed(bool).init(allocator);
    errdefer is_reloadable.deinit();
    is_reloadable.appendNTimes(false, count)?;
    if (!input.runner_starts_entry_points) return is_reloadable;

    const named_opt = if (input.mocks_any_module) null else findModulesNamedByMocks(allocator, input)?;
    if (named_opt == null) {
        for (fid of input.compiled_files) {
            if (input.files[fid.idx()].source_kind == .Program) {
                is_reloadable.items[fid.idx()] = true;
            }
        }
        return is_reloadable;
    }
    let named = named_opt.?;
    defer named.deinit();

    if (named.items.len == 0 && absent.len == 0 && test_files_that_ask_loader.len == 0) {
        return is_reloadable;
    }

    let importers = std.array_list.Managed(FilePair).init(allocator);
    defer importers.deinit();
    let to_follow = std.array_list.Managed(FileId).init(allocator);
    defer to_follow.deinit();

    for (m of named.items) {
        if (m.tag == .File) {
            to_follow.append(m.file)?;
        }
    }

    for (fid of input.compiled_files) {
        const rec = input.files[fid.idx()];
        let has_mock = false;
        for (site of rec.import_sites) {
            if (site.kind == .MockModule) {
                has_mock = true;
                break;
            }
        }
        if (has_mock && !containsFileId(input.preloads, fid) && !containsFileId(input.test_files, fid)) {
            to_follow.append(fid)?;
        }
        if (scan := rec.scan) {
            const limit = @min(rec.import_sites.len, scan.sites.len);
            let i: usize = 0;
            while (i < limit) : (i += 1) {
                const site = rec.import_sites[i];
                const ans = scan.sites[i];
                if (ans.tag != .Module || !bindsImporterToModule(site.kind)) continue;
                if (ans.module.tag == .File) {
                    importers.append(FilePair{ first: ans.module.file, second: fid })?;
                } else if (containsModuleRef(named.items, ans.module) || containsModuleRef(absent, ans.module)) {
                    to_follow.append(fid)?;
                }
            }
        }
    }

    sortAndDedupPairs(&importers);
    for (tf of test_files_that_ask_loader) {
        let imported = false;
        for (pair of importers.items) {
            if (pair.first.id == tf.id) {
                imported = true;
                break;
            }
        }
        if (!imported) {
            to_follow.append(tf)?;
        }
    }

    while (to_follow.items.len > 0) {
        const cur = to_follow.pop().?;
        if (is_reloadable.items[cur.idx()]) continue;
        is_reloadable.items[cur.idx()] = true;
        for (pair of importers.items) {
            if (pair.first.id == cur.id) {
                to_follow.append(pair.second)?;
            }
        }
    }
    return is_reloadable;
}

pub fn isAnyModuleMocked(input: EvictionInput): bool {
    for (fid of input.compiled_files) {
        for (site of input.files[fid.idx()].import_sites) {
            if (site.kind == .MockModule) return true;
        }
    }
    return false;
}

pub fn findTestFilesThatAskLoader(
    allocator: std.mem.Allocator,
    input: EvictionInput,
    run_again: *std.array_list.Managed(ModuleRef),
): std.array_list.Managed(FileId)! {
    let asking = std.array_list.Managed(FileId).init(allocator);
    errdefer asking.deinit();
    for (fid of input.test_files) {
        const rec = input.files[fid.idx()];
        if (scan := rec.scan) {
            let has_mock = false;
            for (site of rec.import_sites) {
                if (site.kind == .MockModule) {
                    has_mock = true;
                    break;
                }
            }
            if (has_mock) continue;
            if (scan.kind == .CommonJs) {
                run_again.append(ModuleRef.fromFile(fid))?;
            } else if (scan.kind == .SourceText && scan.left_to_loader_len > 0) {
                asking.append(fid)?;
            }
        }
    }
    sortAndDedupFileIds(&asking);
    return asking;
}

pub fn findReloadableCommonjsFiles(
    allocator: std.mem.Allocator,
    input: EvictionInput,
    absent: []const ModuleRef,
    is_reloadable: []const bool,
): std.array_list.Managed(FileId)! {
    const count = input.files.len;
    let is_started = std.array_list.Managed(bool).init(allocator);
    defer is_started.deinit();
    is_started.appendNTimes(false, count)?;

    for (ep of input.entry_points) {
        is_started.items[ep.file.idx()] = ep.kind != .LoadedByTestRunner;
    }
    let idx = input.written_entry_point_count;
    while (idx < input.raw_entry_points.len) : (idx += 1) {
        is_started.items[input.raw_entry_points[idx].idx()] = false;
    }
    for (fid of input.preloads) is_started.items[fid.idx()] = true;
    for (fid of input.test_files) is_started.items[fid.idx()] = true;

    let marked = std.array_list.Managed(FileId).init(allocator);
    errdefer marked.deinit();
    for (fid of input.compiled_files) {
        const rec = input.files[fid.idx()];
        if (scan := rec.scan) {
            if (is_reloadable[fid.idx()] &&
                !is_started.items[fid.idx()] &&
                scan.kind == .CommonJs &&
                rec.source_kind == .Program)
            {
                marked.append(fid)?;
            }
        }
    }
    sortAndDedupFileIds(&marked);
    if (marked.items.len == 0 || input.mocks_any_module) return marked;

    const named_opt = findModulesNamedByMocks(allocator, input)?;
    if (named_opt == null) return marked;
    let named = named_opt.?;
    defer named.deinit();

    let importers = std.array_list.Managed(FilePair).init(allocator);
    defer importers.deinit();
    let to_follow = std.array_list.Managed(FileId).init(allocator);
    defer to_follow.deinit();

    for (m of named.items) {
        if (m.tag == .File) to_follow.append(m.file)?;
    }
    for (fid of input.compiled_files) {
        const rec = input.files[fid.idx()];
        for (site of rec.import_sites) {
            if (site.kind == .MockModule) {
                to_follow.append(fid)?;
                break;
            }
        }
        if (scan := rec.scan) {
            const is_es = scan.kind == .SourceText;
            const limit = @min(rec.import_sites.len, scan.sites.len);
            let i: usize = 0;
            while (i < limit) : (i += 1) {
                const site = rec.import_sites[i];
                const ans = scan.sites[i];
                if (ans.tag != .Module || !bindsImporterToModule(site.kind)) continue;
                if (ans.module.tag == .File) {
                    importers.append(FilePair{ first: ans.module.file, second: fid })?;
                } else if (containsModuleRef(absent, ans.module) || (is_es && containsModuleRef(named.items, ans.module))) {
                    to_follow.append(fid)?;
                }
            }
        }
    }
    sortAndDedupPairs(&importers);
    let is_evicted = std.array_list.Managed(bool).init(allocator);
    defer is_evicted.deinit();
    is_evicted.appendNTimes(false, count)?;
    while (to_follow.items.len > 0) {
        const cur = to_follow.pop().?;
        if (is_evicted.items[cur.idx()]) continue;
        is_evicted.items[cur.idx()] = true;
        for (pair of importers.items) {
            if (pair.first.id == cur.id) to_follow.append(pair.second)?;
        }
    }
    let write_idx: usize = 0;
    for (fid of marked.items) {
        if (is_evicted.items[fid.idx()]) {
            marked.items[write_idx] = fid;
            write_idx += 1;
        }
    }
    marked.items.len = write_idx;
    return marked;
}

pub fn fillPlanOfReloads(
    input: EvictionInput,
    is_reloadable: []const bool,
    reloadable_commonjs_files: []const FileId,
    plan: *TestRunPlan,
)! {
    plan.is_reloadable.clearRetainingCapacity();
    plan.is_reloadable.appendSlice(is_reloadable)?;
    plan.is_reloadable_commonjs.clearRetainingCapacity();
    plan.is_reloadable_commonjs.appendNTimes(false, input.files.len)?;
    for (fid of reloadable_commonjs_files) {
        plan.is_reloadable_commonjs.items[fid.idx()] = true;
    }

    let esm_count: usize = 0;
    let cjs_count: usize = 0;
    for (fid of input.compiled_files) {
        if (!is_reloadable[fid.idx()]) continue;
        if (scan := input.files[fid.idx()].scan) {
            if (scan.kind == .SourceText) esm_count += 1;
            if (scan.kind == .CommonJs) cjs_count += 1;
        }
    }
    plan.reloadable_esm_count = esm_count;
    plan.reloadable_cjs_count = cjs_count;
}

pub fn findFilesThatLeave(
    allocator: std.mem.Allocator,
    input: EvictionInput,
): std.array_list.Managed(FileId)! {
    let result = std.array_list.Managed(FileId).init(allocator);
    errdefer result.deinit();
    if (!input.runner_starts_entry_points ||
        (input.any_module_loads_again && input.loads.isAnyFileTakenOut()))
    {
        return result;
    }
    let to_follow = std.array_list.Managed(FileId).init(allocator);
    defer to_follow.deinit();
    to_follow.appendSlice(input.loads.files_taken_out)?;
    to_follow.appendSlice(input.loads.files_changed_on_disk)?;
    if (to_follow.items.len == 0) return result;

    let importers = findImportersByStatements(allocator, input)?;
    defer importers.deinit();
    sortAndDedupPairs(&importers);

    let forms = findForms(allocator, input)?;
    defer forms.deinit();

    let leaves = std.array_list.Managed(bool).init(allocator);
    defer leaves.deinit();
    leaves.appendNTimes(false, input.files.len)?;

    while (to_follow.items.len > 0) {
        const cur = to_follow.pop().?;
        if (leaves.items[cur.idx()]) continue;
        leaves.items[cur.idx()] = true;
        const path = input.files[cur.idx()].public_path;
        for (f of forms.items) {
            if (std.mem.eql(u8, f.base_path, path)) to_follow.append(f.file)?;
        }
        for (pair of importers.items) {
            if (pair.first.id == cur.id) to_follow.append(pair.second)?;
        }
    }

    let i: usize = 0;
    while (i < leaves.items.len) : (i += 1) {
        if (leaves.items[i]) result.append(FileId{ id: i as u32 })?;
    }
    return result;
}

pub fn fillPlanOfLoads(
    input: EvictionInput,
    leaving: []const FileId,
    plan: *TestRunPlan,
)! {
    if (!input.runner_starts_entry_points) return;
    const count = input.files.len;
    plan.may_be_evicted.clearRetainingCapacity();
    plan.may_be_evicted.appendNTimes(false, count)?;
    for (fid of leaving) {
        plan.may_be_evicted.items[fid.idx()] = true;
    }
    plan.is_changed_on_disk_by_run.clearRetainingCapacity();
    plan.is_changed_on_disk_by_run.appendNTimes(false, count)?;
    for (fid of input.loads.files_changed_on_disk) {
        plan.is_changed_on_disk_by_run.items[fid.idx()] = input.files[fid.idx()].source_kind == .Program;
    }
}

pub fn fillPlanOfCopies(
    allocator: std.mem.Allocator,
    input: EvictionInput,
    evicted_all: bool,
    evicted_files: []const FileId,
    mocked_all: bool,
    mocked_modules: []const ModuleRef,
    plan: *TestRunPlan,
)! {
    if (!input.runner_starts_entry_points || evicted_all) return;
    const any_mocked = mocked_all || mocked_modules.len > 0;
    if (evicted_files.len == 0 && !any_mocked && input.loads.files_copied_under_queries.len == 0) {
        return;
    }

    let is_code_changed = false;
    for (fid of input.loads.files_changed_on_disk) {
        if (input.files[fid.idx()].source_kind != .Data) {
            is_code_changed = true;
            break;
        }
    }
    let is_every_file = is_code_changed || mocked_all || evicted_files.len > 0;

    let named = std.array_list.Managed(ModuleRef).init(allocator);
    defer named.deinit();

    for (fid of evicted_files) {
        named.append(ModuleRef.fromFile(fid))?;
    }
    for (m of mocked_modules) {
        named.append(m)?;
    }
    for (fid of input.loads.files_copied_under_queries) {
        named.append(ModuleRef.fromFile(fid))?;
    }

    if (any_mocked) {
        for (fid of input.compiled_files) {
            const rec = input.files[fid.idx()];
            if (std.mem.indexOf(u8, rec.file_name, "/__mocks__/") != null) {
                named.append(ModuleRef.fromFile(fid))?;
            }
            if (scan := rec.scan) {
                const limit = @min(rec.import_sites.len, scan.sites.len);
                let i: usize = 0;
                while (i < limit) : (i += 1) {
                    const site = rec.import_sites[i];
                    if (site.kind != .ImportByTestRunner && site.kind != .RequireByTestRunner) continue;
                    const ans = scan.sites[i];
                    if (ans.tag == .Module) {
                        named.append(ans.module)?;
                    } else if (ans.tag == .AllModules) {
                        is_every_file = true;
                    }
                }
            }
        }
    }

    let is_named = std.array_list.Managed(bool).init(allocator);
    errdefer is_named.deinit();
    is_named.appendNTimes(false, input.files.len)?;

    let lib_mods = std.array_list.Managed(u16).init(allocator);
    defer lib_mods.deinit();

    while (named.items.len > 0) {
        const cur = named.pop().?;
        if (cur.tag == .Runtime) {
            lib_mods.append(cur.runtime_id)?;
            continue;
        }
        if (cur.tag != .File) continue;
        if (is_named.items[cur.file.idx()]) continue;
        is_named.items[cur.file.idx()] = true;

        const rec = input.files[cur.file.idx()];
        if (scan := rec.scan) {
            const limit = @min(rec.import_sites.len, scan.sites.len);
            let i: usize = 0;
            while (i < limit) : (i += 1) {
                const site = rec.import_sites[i];
                const ans = scan.sites[i];
                if ((site.kind == .ExportFrom || site.kind == .ExportStar) && ans.tag == .Module) {
                    named.append(ans.module)?;
                }
            }
        }
    }

    for (rid of lib_mods.items) {
        plan.exposeRuntimeModule(rid)?;
    }

    plan.named_by_copies.~init();
    if (is_every_file) {
        is_named.deinit();
        plan.named_by_copies = NamedByCopies.initEvery(allocator);
    } else {
        plan.named_by_copies = NamedByCopies.initFiles(move is_named);
    }
}

// ============================================================================
// Self-verification tests for test_run_evictions logic
// ============================================================================

pub fn testAbsentModuleKeyResolution(allocator: std.mem.Allocator)! {
    let pkg = absentModuleKey(allocator, "/project/src/a.test.ts", "some-pkg")?;
    defer pkg.deinit();
    std.testing.expect(std.mem.eql(u8, pkg.items, "some-pkg"))?;

    let rel = absentModuleKey(allocator, "/project/src/a.test.ts", "../lib/helper")?;
    defer rel.deinit();
    std.testing.expect(std.mem.eql(u8, rel.items, "/project/lib/helper"))?;
}

pub fn testIsMarkedAndIsAmong()! {
    const flags: [3]bool = [false, true, false];
    std.testing.expect(!isMarked(flags[0..], ModuleRef.fromFile(FileId{ id: 0 })))?;
    std.testing.expect(isMarked(flags[0..], ModuleRef.fromFile(FileId{ id: 1 })))?;
    std.testing.expect(!isMarked(flags[0..], ModuleRef.fromRuntime(1)))?;

    const leaving: [2]FileId = [FileId{ id: 1 }, FileId{ id: 4 }];
    std.testing.expect(isAmong(leaving[0..], ModuleRef.fromFile(FileId{ id: 1 })))?;
    std.testing.expect(isAmong(leaving[0..], ModuleRef.fromFile(FileId{ id: 4 })))?;
    std.testing.expect(!isAmong(leaving[0..], ModuleRef.fromFile(FileId{ id: 2 })))?;
}
