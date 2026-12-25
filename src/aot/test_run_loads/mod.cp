// Source: bun-v1.5.0 src/aot/test_run_loads/mod.rs | Eco: decouple

pub import changed_on_disk from "./changed_on_disk.cp";
pub import factories_in_flight from "./factories_in_flight.cp";
pub import keys_of_cache from "./keys_of_cache.cp";
import report from "../test_run_report/mod.cp";
import builtins_table from "../builtins/table.cp";
import diag_codes from "../diagnostic_codes.cp";

pub type Atom = u32; pub type ExprId = u32; pub type FileId = u32;
pub type BuiltinId = builtins_table.BuiltinId; pub type RuntimeModule = keys_of_cache.RuntimeModule;
pub type FileOfKey = keys_of_cache.FileOfKey; pub type WhyEveryFile = keys_of_cache.WhyEveryFile;
pub type KeyPair = keys_of_cache.KeyPair; pub type StartOfKeyTakenOut = keys_of_cache.StartOfKeyTakenOut;
pub type WhyAt = keys_of_cache.WhyAt; pub type TextOfRunArena = keys_of_cache.TextOfRunArena;
pub type SpelledQuery = changed_on_disk.SpelledQuery;
pub const NODE_NONE: u32 = 0xFFFF_FFFF;

pub fn describeWhyEveryFile(why: WhyEveryFile): []const u8 {
    return switch (why) {
        .NamesPlugin => "names Bun.plugin",
        .LoadsFileUnderQuery => "loads a file under a query",
        .TakesOutUnderUnknownKey => "takes a key out of require.cache that it does not spell",
        .HandsEntryOnUnderUnknownKey => "hands on an entry of require.cache under a key that it does not spell",
        .HandsTableOn => "hands require.cache on",
        .StoresLoader => "stores a loader into Module._extensions",
        .ResetsModules => "names resetModules of the test runner",
    };
}

pub fn whyTakesFilesOut(why: WhyEveryFile): bool {
    return switch (why) {
        .TakesOutUnderUnknownKey, .HandsEntryOnUnderUnknownKey, .HandsTableOn, .ResetsModules => true,
        .NamesPlugin, .LoadsFileUnderQuery, .StoresLoader => false,
    };
}

pub fn noticeOfWhyEveryFile(why: WhyEveryFile): ([]const u8)? {
    return switch (why) {
        .NamesPlugin => "This uses Bun.plugin",
        .LoadsFileUnderQuery => "This loads a file with a query string",
        .TakesOutUnderUnknownKey => "This deletes a module from require.cache under a key that the build can't work out",
        .HandsEntryOnUnderUnknownKey => "This passes on an entry of require.cache under a key that the build can't work out",
        .HandsTableOn => "This file passes require.cache to code that may delete anything from it",
        .StoresLoader => "This file may register a loader for a file extension",
        .ResetsModules => null,
    };
}

pub struct LoadsOfFile {
    files_taken_out: std.array_list.Managed(FileOfKey),
    parts_of_keys_taken_out: std.array_list.Managed(KeyPair),
    starts_of_keys_taken_out: std.array_list.Managed(StartOfKeyTakenOut),
    text_arena: TextOfRunArena,
    takes_any_file_out: WhyAt? = null,
    names_file_with_query: u32? = null,
    paths_in_front_of_queries: std.array_list.Managed(SpelledQuery),
    starts_of_keys_stored: std.array_list.Managed(KeyPair),
    stores_under_key_nobody_reads: bool = false,
    sites_mocked_by_factories_that_may_wait: std.array_list.Managed(u32),

    static fn init(allocator: std.mem.Allocator): LoadsOfFile {
        return LoadsOfFile{
            files_taken_out: std.array_list.Managed(FileOfKey).init(allocator),
            parts_of_keys_taken_out: std.array_list.Managed(KeyPair).init(allocator),
            starts_of_keys_taken_out: std.array_list.Managed(StartOfKeyTakenOut).init(allocator),
            text_arena: TextOfRunArena.init(allocator),
            paths_in_front_of_queries: std.array_list.Managed(SpelledQuery).init(allocator),
            starts_of_keys_stored: std.array_list.Managed(KeyPair).init(allocator),
            sites_mocked_by_factories_that_may_wait: std.array_list.Managed(u32).init(allocator),
        };
    }

    ~init() {
        _.files_taken_out.deinit();
        _.parts_of_keys_taken_out.deinit();
        _.starts_of_keys_taken_out.deinit();
        _.text_arena.~init();
        _.paths_in_front_of_queries.deinit();
        _.starts_of_keys_stored.deinit();
        _.sites_mocked_by_factories_that_may_wait.deinit();
    }
}

pub struct ExprSightInfo { builtin_id: BuiltinId? = null, is_object_of_member: bool = false, start_pos: u32 = 0 }
pub struct FileBuiltinsSummary {
    loses_sight_of_module_cache: bool = false, resets_modules: bool = false, hands_module_cache_on: bool = false,
    names_plugin: bool = false, mentioned: []const BuiltinId = "", exprs: []const ExprSightInfo = "",
    keys_taken_out: []const keys_of_cache.KeyOfModuleCache = "", keys_handed_on: []const keys_of_cache.KeyOfModuleCache = "",
}
fn isModuleCacheBuiltin(id: BuiltinId): bool { return builtins_table.canonical_id(id) == .RequireCache; }
fn isTableOfLoadersBuiltin(id: BuiltinId): bool { return builtins_table.canonical_id(id) == .ModuleExtensions; }
fn minOpt(prev: u32?, at: u32): u32 { return if (prev != null) @min(prev.?, at) else at; }

pub fn lookAtWhatGoesOutOfSight(builtins: FileBuiltinsSummary, found: *LoadsOfFile) {
    if (!builtins.loses_sight_of_module_cache && !builtins.resets_modules) return;
    let plugin_at: u32? = null;
    let table_at: u32? = null;
    let loaders_at: u32? = null;
    let reset_at: u32? = null;
    for (expr of builtins.exprs) {
        const named = expr.builtin_id ?? continue;
        if (builtins_table.is_plugin(named)) {
            plugin_at = minOpt(plugin_at, expr.start_pos);
        } else if (isModuleCacheBuiltin(named) && !expr.is_object_of_member) {
            table_at = minOpt(table_at, expr.start_pos);
        } else if (isTableOfLoadersBuiltin(named)) {
            loaders_at = minOpt(loaders_at, expr.start_pos);
        } else if (builtins_table.resets_modules(named)) {
            reset_at = minOpt(reset_at, expr.start_pos);
        }
    }
    let mentions_plugin = false;
    for (id of builtins.mentioned) {
        if (builtins_table.is_plugin(id)) { mentions_plugin = true; break; }
    }
    let why: WhyEveryFile = .StoresLoader;
    let at_opt: u32? = loaders_at;
    if (builtins.hands_module_cache_on) {
        why = .HandsTableOn; at_opt = table_at;
    } else if (builtins.resets_modules) {
        why = .ResetsModules; at_opt = reset_at;
    } else if (mentions_plugin) {
        why = .NamesPlugin; at_opt = plugin_at;
    } else if (builtins.names_plugin) {
        why = .ResetsModules; at_opt = reset_at;
    }
    found.takes_any_file_out = WhyAt{ why: why, at: at_opt ?? 0 };
    found.stores_under_key_nobody_reads = builtins.hands_module_cache_on;
}

pub struct FileScanInputs {
    changed_file: changed_on_disk.FinishedFile = changed_on_disk.FinishedFile{},
    keys_file: keys_of_cache.FinishedFileView = keys_of_cache.FinishedFileView{},
    factory_file: factories_in_flight.FinishedFile = factories_in_flight.FinishedFile{},
    builtins: FileBuiltinsSummary = FileBuiltinsSummary{},
}

pub fn lookAtLoadsOfFile(allocator: std.mem.Allocator, inputs: FileScanInputs): LoadsOfFile! {
    let queries = changed_on_disk.namesFileWithQuery(allocator, inputs.changed_file)?;
    let found = LoadsOfFile.init(allocator);
    found.names_file_with_query = queries.unspelled_at;
    found.paths_in_front_of_queries.appendSlice(queries.spelled.items)?;
    lookAtWhatGoesOutOfSight(inputs.builtins, *found);
    let keys_col = keys_of_cache.KeysCollector.init(allocator);
    keys_of_cache.lookAtKeys(inputs.keys_file, inputs.builtins.keys_taken_out, inputs.builtins.keys_handed_on, *keys_col)?;
    found.files_taken_out.appendSlice(keys_col.files_taken_out.items)?;
    found.parts_of_keys_taken_out.appendSlice(keys_col.parts_of_keys_taken_out.items)?;
    found.starts_of_keys_taken_out.appendSlice(keys_col.starts_of_keys_taken_out.items)?;
    found.starts_of_keys_stored.appendSlice(keys_col.starts_of_keys_stored.items)?;
    found.text_arena.nodes.appendSlice(keys_col.text_arena.nodes.items)?;
    if (found.takes_any_file_out == null) found.takes_any_file_out = keys_col.takes_any_file_out;
    if (keys_col.stores_under_key_nobody_reads) found.stores_under_key_nobody_reads = true;
    let fac_col = factories_in_flight.LoadsSitesCollector.init(allocator);
    factories_in_flight.lookAtFactoriesThatMayWait(inputs.factory_file, *fac_col)?;
    found.sites_mocked_by_factories_that_may_wait.appendSlice(fac_col.sites_mocked_by_factories_that_may_wait.items)?;
    return move found;
}

pub enum AnyFile: u8 {
    LoadsOnce = 0,
    MayLoadAgain = 1,
    MayBeTakenOut = 2,
}

pub struct WhyEveryFileEntry {
    file: FileId,
    why: WhyEveryFile,
    at: u32,
}

pub struct LoadsOfRun {
    any_file: AnyFile = .LoadsOnce,
    files_taken_out: std.array_list.Managed(FileId),
    files_changed_on_disk: std.array_list.Managed(FileId),
    files_copied_under_queries: std.array_list.Managed(FileId),
    library_modules_that_entries_may_answer: std.array_list.Managed(RuntimeModule),
    why_every_file: std.array_list.Managed(WhyEveryFileEntry),

    static fn init(allocator: std.mem.Allocator): LoadsOfRun {
        return LoadsOfRun{
            files_taken_out: std.array_list.Managed(FileId).init(allocator),
            files_changed_on_disk: std.array_list.Managed(FileId).init(allocator),
            files_copied_under_queries: std.array_list.Managed(FileId).init(allocator),
            library_modules_that_entries_may_answer: std.array_list.Managed(RuntimeModule).init(allocator),
            why_every_file: std.array_list.Managed(WhyEveryFileEntry).init(allocator),
        };
    }

    ~init() {
        _.files_taken_out.deinit();
        _.files_changed_on_disk.deinit();
        _.files_copied_under_queries.deinit();
        _.library_modules_that_entries_may_answer.deinit();
        _.why_every_file.deinit();
    }

    fn isEveryFile(): bool { return _.any_file != .LoadsOnce; }
    fn isAnyFileTakenOut(): bool { return _.any_file == .MayBeTakenOut; }
    fn readsFilesFromDisk(): bool {
        return _.isEveryFile() ||
            _.files_taken_out.items.len > 0 ||
            _.files_changed_on_disk.items.len > 0 ||
            _.files_copied_under_queries.items.len > 0;
    }
}

pub struct RunFileRecord {
    file_name: []const u8 = "",
    is_compiled: bool = false,
    has_parsed_source: bool = false,
    loads: *const LoadsOfFile? = null,
    code_answers: []const factories_in_flight.CodeAnswer = "",
}

pub struct RunFilesContext {
    atoms: changed_on_disk.AtomTable = changed_on_disk.AtomTable{},
    records: []const RunFileRecord = "",
    compiled_files: []const FileId = "",
    changed_view: changed_on_disk.FilesView = changed_on_disk.FilesView{},
    factories_view: factories_in_flight.FilesView = factories_in_flight.FilesView{},
    working_directory: []const u8 = ".",

    fn moduleName(file: FileId): []const u8 {
        return if (file < _.records.len) _.records[file].file_name else "";
    }

    fn isCompiled(file: FileId): bool {
        return file < _.records.len && _.records[file].is_compiled;
    }

    fn findByPath(path: []const u8): FileId? {
        let idx: usize = 0;
        for (r of _.records) {
            if (std.mem.eql(u8, r.file_name, path)) return @intCast(idx);
            idx += 1;
        }
        return null;
    }
}

fn isAbsolutePath(path: []const u8): bool {
    return (path.len >= 1 && path[0] == '/') || (path.len >= 3 && path[1] == ':' && (path[2] == '/' || path[2] == '\\'));
}

fn addFilesOfKey(ctx: RunFilesContext, file: FileId, key: FileOfKey, found: *std.array_list.Managed(FileId))! {
    if (key.tag == .Path) {
        const path = ctx.atoms.bytes(key.value);
        if (isAbsolutePath(path)) {
            if (f := ctx.findByPath(path)) found.append(f)?;
        }
        return;
    }
    if (file >= ctx.records.len) return;
    const answers = ctx.records[file].code_answers;
    if (key.value >= answers.len) return;
    const ans = answers[key.value];
    if (ans.tag == .File) found.append(ans.file)?
    else if (ans.tag == .ComputedModules) found.appendSlice(ans.computed_files)?;
}

fn readTextOfRun(
    allocator: std.mem.Allocator,
    ctx: RunFilesContext,
    file: FileId,
    arena: TextOfRunArena,
    node_idx: u32,
): (std.array_list.Managed(u8)?)! {
    if (node_idx >= arena.nodes.items.len) return null;
    const node = arena.nodes.items[node_idx];
    switch (node.tag) {
        .Text => {
            let buf = std.array_list.Managed(u8).init(allocator);
            buf.appendSlice(ctx.atoms.bytes(node.atom_or_site))?;
            return move buf;
        },
        .PathOfSite => {
            if (file >= ctx.records.len) return null;
            const answers = ctx.records[file].code_answers;
            if (node.atom_or_site >= answers.len || answers[node.atom_or_site].tag != .File) return null;
            let buf = std.array_list.Managed(u8).init(allocator);
            buf.appendSlice(ctx.moduleName(answers[node.atom_or_site].file))?;
            return move buf;
        },
        .Dirname => {
            const inner_opt = readTextOfRun(allocator, ctx, file, arena, node.left)?;
            let inner = inner_opt ?? return null;
            defer inner.deinit();
            let buf = std.array_list.Managed(u8).init(allocator);
            buf.appendSlice(changed_on_disk.parentDirectory(inner.items))?;
            return move buf;
        },
        .Concatenation => {
            const first_opt = readTextOfRun(allocator, ctx, file, arena, node.left)?;
            let first = first_opt ?? return null;
            const second_opt = readTextOfRun(allocator, ctx, file, arena, node.right)?;
            if (second_opt == null) {
                first.deinit();
                return null;
            }
            let s = second_opt.?;
            defer s.deinit();
            first.appendSlice(s.items)?;
            return move first;
        },
        .Separator => {
            let buf = std.array_list.Managed(u8).init(allocator);
            buf.append('/')?;
            return move buf;
        },
    }
}

pub fn addPathsReadUnderQueries(
    allocator: std.mem.Allocator,
    files: changed_on_disk.FilesView,
    file: FileId,
    loads: LoadsOfFile,
    paths: *std.array_list.Managed(std.array_list.Managed(u8)),
)! {
    for (q of loads.paths_in_front_of_queries.items) {
        changed_on_disk.addPathsWithQuery(allocator, files, file, q.text, paths)?;
    }
}

fn whyEntryLessThan(_: void, a: WhyEveryFileEntry, b: WhyEveryFileEntry): bool {
    return if (a.file != b.file) a.file < b.file else a.at < b.at;
}

fn fileIdLessThan(_: void, a: FileId, b: FileId): bool { return a < b; }
fn sliceLessThan(_: void, a: []const u8, b: []const u8): bool { return std.mem.order(u8, a, b) == .lt; }

fn dedupFileIds(list: *std.array_list.Managed(FileId)) {
    if (list.items.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < list.items.len) : (r += 1) {
        if (list.items[r] != list.items[w - 1]) { list.items[w] = list.items[r]; w += 1; }
    }
    list.items.len = w;
}

pub fn collectLoadsOfRun(allocator: std.mem.Allocator, ctx: RunFilesContext): LoadsOfRun! {
    let run = LoadsOfRun.init(allocator);
    let changed = changed_on_disk.ChangedOnDisk.init(allocator);
    let keys_stored = std.array_list.Managed(KeyPair).init(allocator);
    defer keys_stored.deinit();
    let is_any_key_stored = false;
    let mocked_waiting = std.array_list.Managed(FileId).init(allocator);
    defer mocked_waiting.deinit();

    for (file of ctx.compiled_files) {
        if (file >= ctx.records.len || !ctx.records[file].has_parsed_source || ctx.records[file].loads == null) {
            run.any_file = .MayBeTakenOut;
            continue;
        }
        const loads_ptr = ctx.records[file].loads.?;
        for (key of loads_ptr.files_taken_out.items) addFilesOfKey(ctx, file, key, *run.files_taken_out)?;
        for (site of loads_ptr.sites_mocked_by_factories_that_may_wait.items) {
            addFilesOfKey(ctx, file, FileOfKey{ tag: .Site, value: site }, *mocked_waiting)?;
        }
        for (kp of loads_ptr.parts_of_keys_taken_out.items) {
            const raw_start = ctx.atoms.bytes(kp.start);
            let start_buf = if (raw_start.len > 0 && raw_start[0] == '.')
                changed_on_disk.writeWholeStart(allocator, changed_on_disk.parentDirectory(ctx.moduleName(file)), raw_start)?
            else blk: {
                let b = std.array_list.Managed(u8).init(allocator);
                b.appendSlice(raw_start)?;
                break :blk move b;
            };
            defer start_buf.deinit();
            for (cand of ctx.compiled_files) {
                const p = ctx.moduleName(cand);
                if (end_atom := kp.end) {
                    const eb = ctx.atoms.bytes(end_atom);
                    if (p.len >= start_buf.items.len + eb.len && std.mem.startsWith(u8, p, start_buf.items) && std.mem.endsWith(u8, p, eb)) {
                        run.files_taken_out.append(cand)?;
                    }
                } else if (std.mem.eql(u8, p, start_buf.items)) {
                    run.files_taken_out.append(cand)?;
                }
            }
        }
        let unread_start: u32? = null;
        for (st of loads_ptr.starts_of_keys_taken_out.items) {
            const text_opt = readTextOfRun(allocator, ctx, file, loads_ptr.text_arena, st.text_root)?;
            if (t := text_opt) {
                let tb = t;
                defer tb.deinit();
                if (isAbsolutePath(tb.items)) {
                    for (cand of ctx.compiled_files) {
                        if (std.mem.startsWith(u8, ctx.moduleName(cand), tb.items)) run.files_taken_out.append(cand)?;
                    }
                } else if (unread_start == null) unread_start = st.at;
            } else if (unread_start == null) {
                unread_start = st.at;
            }
        }
        let under_query = loads_ptr.names_file_with_query;
        for (q of loads_ptr.paths_in_front_of_queries.items) {
            const copied_opt = changed_on_disk.findFileInFrontOfQuery(allocator, ctx.changed_view, file, q.text)?;
            if (copied := copied_opt) {
                if (ctx.isCompiled(copied)) run.files_copied_under_queries.append(copied)?
                else under_query = minOpt(under_query, q.at);
            } else {
                under_query = minOpt(under_query, q.at);
            }
        }
        if (w := loads_ptr.takes_any_file_out) run.why_every_file.append(WhyEveryFileEntry{ file: file, why: w.why, at: w.at })?;
        if (at := unread_start) run.why_every_file.append(WhyEveryFileEntry{ file: file, why: .TakesOutUnderUnknownKey, at: at })?;
        if (at := under_query) run.why_every_file.append(WhyEveryFileEntry{ file: file, why: .LoadsFileUnderQuery, at: at })?;
        keys_stored.appendSlice(loads_ptr.starts_of_keys_stored.items)?;
        if (loads_ptr.stores_under_key_nobody_reads) is_any_key_stored = true;
        changed.lookAtChangedPaths(ctx.changed_view, ctx.working_directory, file)?;
    }

    for (entry of run.why_every_file.items) {
        const next_any: AnyFile = if (whyTakesFilesOut(entry.why)) .MayBeTakenOut else .MayLoadAgain;
        if (@intFromEnum(next_any) > @intFromEnum(run.any_file)) run.any_file = next_any;
    }
    std.mem.sort(WhyEveryFileEntry, run.why_every_file.items, {}, whyEntryLessThan);
    std.mem.sort(FileId, mocked_waiting.items, {}, fileIdLessThan);
    dedupFileIds(*mocked_waiting);
    let behind = factories_in_flight.findFilesTakenOutBehindFactories(allocator, ctx.factories_view, mocked_waiting.items)?;
    defer behind.deinit();
    report.sayFilesTakenOutBehindFactories(allocator, behind.items.len);
    run.files_taken_out.appendSlice(behind.items)?;
    let w_out: usize = 0;
    for (f of run.files_taken_out.items) {
        if (ctx.isCompiled(f)) { run.files_taken_out.items[w_out] = f; w_out += 1; }
    }
    run.files_taken_out.items.len = w_out;
    std.mem.sort(FileId, run.files_taken_out.items, {}, fileIdLessThan);
    dedupFileIds(*run.files_taken_out);
    std.mem.sort(FileId, run.files_copied_under_queries.items, {}, fileIdLessThan);
    dedupFileIds(*run.files_copied_under_queries);
    let changed_files = changed.findFiles(ctx.changed_view)?;
    defer changed_files.deinit();
    run.files_changed_on_disk.appendSlice(changed_files.items)?;
    const ks = if (is_any_key_stored)
        keys_of_cache.KeysStored{ tag: .Any }
    else
        keys_of_cache.KeysStored{ tag: .Listed, listed: keys_stored.items };
    let ans_mods = keys_of_cache.findLibraryModulesThatEntriesMayAnswer(allocator, keys_of_cache.AtomInterner{ entries: ctx.atoms.entries }, ks)?;
    defer ans_mods.deinit();
    run.library_modules_that_entries_may_answer.appendSlice(ans_mods.items)?;
    for (entry of run.why_every_file.items) {
        report.sayWhyEveryFile(allocator, ctx.moduleName(entry.file), describeWhyEveryFile(entry.why));
    }
    let changed_names = std.array_list.Managed([]const u8).init(allocator);
    defer changed_names.deinit();
    for (f of run.files_changed_on_disk.items) changed_names.append(ctx.moduleName(f))?;
    std.mem.sort([]const u8, changed_names.items, {}, sliceLessThan);
    let prev_name: ([]const u8)? = null;
    for (nm of changed_names.items) {
        if (p := prev_name) { if (std.mem.eql(u8, p, nm)) continue; }
        prev_name = nm;
        report.sayFileChangedOnDisk(allocator, nm);
    }
    report.sayEntriesMayAnswer(allocator, run.library_modules_that_entries_may_answer.items.len);
    return move run;
}

pub struct DiagnosticWarning {
    code: diag_codes.Code,
    file: FileId,
    start: u32,
    end: u32,
    sentence: []const u8,
}

fn containsSortedFileId(sorted: []const FileId, target: FileId): bool {
    let lo: usize = 0; let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted[mid] == target) return true;
        if (sorted[mid] < target) lo = mid + 1 else hi = mid;
    }
    return false;
}

pub fn warnWhereEveryFileMayLoadAgain(
    warnings: *std.array_list.Managed(DiagnosticWarning),
    loads: LoadsOfRun,
    left_out: []const FileId,
)! {
    for (entry of loads.why_every_file.items) {
        const sentence = noticeOfWhyEveryFile(entry.why) ?? continue;
        if (containsSortedFileId(left_out, entry.file)) continue;
        warnings.append(DiagnosticWarning{
            code: .EveryFileMayLoadAgain,
            file: entry.file,
            start: entry.at,
            end: entry.at,
            sentence: sentence,
        })?;
    }
}
