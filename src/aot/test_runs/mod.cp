// Source: bun-v1.5.0 src/aot/test_runs/mod.rs | Eco: decouple

pub import files_of_run from "./files_of_run.cp";
pub import names_from_outside from "./names_from_outside.cp";
pub import out_of_sight from "./out_of_sight.cp";
pub import texts from "./texts.cp";
import loads_mod from "../test_run_loads/mod.cp";
import report from "../test_run_report/mod.cp";
import builtins_table from "../builtins/table.cp";
import load_names from "../load/contents/load_names.cp";

pub type Atom = u32; pub type ExprId = u32; pub type FileId = u32;
pub type BuiltinId = builtins_table.BuiltinId; pub type RuntimeModule = load_names.RuntimeModule;
pub type LeftOpenByText = texts.LeftOpenByText; pub type FoundInTexts = texts.FoundInTexts;
pub type WhoseFile = files_of_run.WhoseFile; pub type LoadsOfFile = loads_mod.LoadsOfFile;
pub type LoadsOfRun = loads_mod.LoadsOfRun; pub type CountsOfScan = report.CountsOfScan;
pub struct AtomPair { first: Atom, second: Atom }
pub struct BuiltinAtomPair { holder: BuiltinId, name: Atom }
pub struct SiteAtomPair { site: u32, text: Atom }

pub struct FileOfRun {
    takes_from_test_runner: bool = false,
    runs_unseen_code: bool = false,
    evaluates_unknown_text: bool = false,
    evaluates_unknown_text_among_its_names: bool = false,
    in_texts_written: FoundInTexts,
    in_texts_handed_on: FoundInTexts,
    spies_under_names_from_outside: bool = false,
    spies_under_names_that_nobody_reads: bool = false,
    spies_read: std.array_list.Managed(ExprId),
    names_of_spies_read: std.array_list.Managed(Atom),
    texts_passed: std.array_list.Managed(SiteAtomPair),
    names_stored_on_unknown_objects: std.array_list.Managed(Atom),
    names_stored_above_literals: std.array_list.Managed(BuiltinAtomPair),
    closed_holders_out_of_sight: std.array_list.Managed(BuiltinId),
    loads: LoadsOfFile,

    static fn init(allocator: std.mem.Allocator): FileOfRun {
        return FileOfRun{
            in_texts_written: FoundInTexts.init(allocator),
            in_texts_handed_on: FoundInTexts.init(allocator),
            spies_read: std.array_list.Managed(ExprId).init(allocator),
            names_of_spies_read: std.array_list.Managed(Atom).init(allocator),
            texts_passed: std.array_list.Managed(SiteAtomPair).init(allocator),
            names_stored_on_unknown_objects: std.array_list.Managed(Atom).init(allocator),
            names_stored_above_literals: std.array_list.Managed(BuiltinAtomPair).init(allocator),
            closed_holders_out_of_sight: std.array_list.Managed(BuiltinId).init(allocator),
            loads: LoadsOfFile.init(allocator),
        };
    }

    ~init() {
        _.in_texts_written.~init();
        _.in_texts_handed_on.~init();
        _.spies_read.deinit();
        _.names_of_spies_read.deinit();
        _.texts_passed.deinit();
        _.names_stored_on_unknown_objects.deinit();
        _.names_stored_above_literals.deinit();
        _.closed_holders_out_of_sight.deinit();
        _.loads.~init();
    }
}

pub struct ImportSiteSummary {
    is_dynamic_load: bool = false,
    is_mock_module: bool = false,
    is_dead: bool = false,
    host_module_id: u16? = null,
    constant_specifier_atoms: []const Atom = "",
    has_non_constant_specifier: bool = false,
    has_query_in_pattern: bool = false,
}

fn loadsTestRunner(host_module_id: u16?): bool {
    const raw = host_module_id ?? return false;
    const rm = RuntimeModule.from_registry_id(raw) ?? return false;
    return rm == .BunTest;
}

fn loadsUnseenCode(atom_bytes: []const []const u8, site: ImportSiteSummary): bool {
    if (site.has_query_in_pattern) return true;
    if (site.has_non_constant_specifier && site.is_dynamic_load) return true;
    for (a of site.constant_specifier_atoms) {
        const bytes = if (a < atom_bytes.len) atom_bytes[a] else "";
        if (std.mem.indexOfScalar(u8, bytes, '?') != null) return true;
    }
    return false;
}

pub struct LookAtFileInput {
    runs_tests: bool = false,
    source_len: usize = 0,
    path: []const u8 = "",
    mentioned_builtins: []const BuiltinId = "",
    import_sites: []const ImportSiteSummary = "",
    atom_bytes: []const []const u8 = "",
    evaluated_text_calls: []const ExprId = "",
    evaluated_text_bodies: []const []const u8 = "",
    dead_exprs: []const bool = "",
    oos_view: out_of_sight.FinishedFileView = out_of_sight.FinishedFileView{},
    oos_builtins: out_of_sight.ResolvedBuiltinsView = out_of_sight.ResolvedBuiltinsView{},
    names_view: names_from_outside.FinishedFileView = names_from_outside.FinishedFileView{},
    text_tree: texts.TreeView = texts.TreeView{},
    loads_inputs: loads_mod.FileScanInputs = loads_mod.FileScanInputs{},
}

pub fn lookAtFileOfRun(
    allocator: std.mem.Allocator,
    input: LookAtFileInput,
    atoms: *texts.InternerTable,
): FileOfRun! {
    if (!input.runs_tests || input.source_len == 0) return FileOfRun.init(allocator);
    let found = FileOfRun.init(allocator);
    let loads = loads_mod.lookAtLoadsOfFile(allocator, input.loads_inputs)?;
    found.loads.~init();
    found.loads = move loads;
    for (id of input.mentioned_builtins) {
        if (builtins_table.returns_test_runner(id)) {
            found.takes_from_test_runner = true;
            break;
        }
    }
    for (site of input.import_sites) {
        if (site.is_dead) continue;
        if (loadsTestRunner(site.host_module_id)) found.takes_from_test_runner = true;
        if (loadsUnseenCode(input.atom_bytes, site)) found.runs_unseen_code = true;
    }
    const is_in_pkg = files_of_run.isInNodeModules(input.path);
    const reads_texts = !is_in_pkg || input.evaluated_text_bodies.len > 0;
    let text_reader = texts.TextReader.init(allocator, input.text_tree);
    if (reads_texts && is_in_pkg) {
        const n = @min(input.evaluated_text_calls.len, input.evaluated_text_bodies.len);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            text_reader.keepWhole(input.evaluated_text_calls[i], input.evaluated_text_bodies[i])?;
        }
    }
    let objects = out_of_sight.ObjectsOutOfSight.init(allocator, input.oos_view, input.oos_builtins);
    let names = names_from_outside.NamesFromOutside.init(allocator, input.names_view, is_in_pkg);
    const expr_count = @max(input.oos_view.hir.exprs.len, @max(input.names_view.exprs.len, input.text_tree.exprs.len));
    let ei: u32 = 0;
    while (ei < expr_count) : (ei += 1) {
        if (ei < input.dead_exprs.len && input.dead_exprs[ei]) continue;
        if (reads_texts && !is_in_pkg && ei < input.text_tree.exprs.len) {
            text_reader.lookAt(ei, input.text_tree.exprs[ei].kind)?;
        }
        if (ei < input.oos_view.hir.exprs.len) {
            objects.lookAt(ei, input.oos_view.hir.exprs[ei].kind)?;
        }
        if (ei < input.names_view.exprs.len) {
            names.lookAt(ei, input.names_view.exprs[ei].kind)?;
        }
    }
    found.evaluates_unknown_text = objects.evaluates_unknown_text;
    found.evaluates_unknown_text_among_its_names = objects.evaluates_unknown_text_among_its_names;
    if (objects.evaluates_unknown_text) found.runs_unseen_code = true;
    let closed = objects.takeClosedHolders(allocator)?;
    defer closed.deinit();
    found.closed_holders_out_of_sight.appendSlice(closed.items)?;
    if (reads_texts) {
        let pair = text_reader.finish(atoms)?;
        found.in_texts_written.~init();
        found.in_texts_written = move pair.written;
        found.in_texts_handed_on.~init();
        found.in_texts_handed_on = move pair.handed_on;
    }
    let nf = names.finish()?;
    found.spies_under_names_from_outside = nf.spies_under_names_from_outside;
    found.spies_under_names_that_nobody_reads = nf.spies_under_names_that_nobody_reads;
    found.spies_read.appendSlice(nf.spies_read.items)?;
    found.names_of_spies_read.appendSlice(nf.names_of_spies_read.items)?;
    for (tp of nf.texts_passed.items) {
        found.texts_passed.append(SiteAtomPair{ site: tp.site, text: tp.text })?;
    }
    found.names_stored_on_unknown_objects.appendSlice(nf.names_stored_on_unknown_objects.items)?;
    for (ab of nf.names_stored_above_literals.items) {
        found.names_stored_above_literals.append(BuiltinAtomPair{ holder: ab.holder, name: ab.name })?;
    }
    return move found;
}

pub struct TestRunPlan {
    is_test_file: std.array_list.Managed(bool),
    has_read_only_builtins: std.array_list.Managed(bool),
    rejects_uncompiled_code: std.array_list.Managed(bool),
    is_changed_on_disk_by_run: std.array_list.Managed(bool),
    may_be_evicted: std.array_list.Managed(bool),
    is_reloadable: std.array_list.Managed(bool),
    is_reloadable_commonjs: std.array_list.Managed(bool),

    static fn init(allocator: std.mem.Allocator): TestRunPlan {
        return TestRunPlan{
            is_test_file: std.array_list.Managed(bool).init(allocator),
            has_read_only_builtins: std.array_list.Managed(bool).init(allocator),
            rejects_uncompiled_code: std.array_list.Managed(bool).init(allocator),
            is_changed_on_disk_by_run: std.array_list.Managed(bool).init(allocator),
            may_be_evicted: std.array_list.Managed(bool).init(allocator),
            is_reloadable: std.array_list.Managed(bool).init(allocator),
            is_reloadable_commonjs: std.array_list.Managed(bool).init(allocator),
        };
    }

    ~init() {
        _.is_test_file.deinit();
        _.has_read_only_builtins.deinit();
        _.rejects_uncompiled_code.deinit();
        _.is_changed_on_disk_by_run.deinit();
        _.may_be_evicted.deinit();
        _.is_reloadable.deinit();
        _.is_reloadable_commonjs.deinit();
    }

    static fn has(set: []const bool, module: ModuleRef): bool {
        return switch (module.kind) {
            .File, .Inner, .Facade, .Check => module.file < set.len && set[module.file],
            .Runtime, .External => false,
        };
    }
}

pub enum ModuleRefKind: u8 { File = 0, Inner = 1, Facade = 2, Check = 3, Runtime = 4, External = 5 }
pub struct ModuleRef { kind: ModuleRefKind = .File, file: FileId = 0 }
pub const MODULE_FLAG_HAS_READ_ONLY_BUILTINS: u32 = 1 << 0;
pub const MODULE_FLAG_REJECTS_UNCOMPILED_CODE: u32 = 1 << 1;
pub const MODULE_FLAG_IS_CHANGED_ON_DISK_BY_RUN: u32 = 1 << 2;
pub const MODULE_FLAG_IS_RELOADABLE: u32 = 1 << 3;

pub fn flagsOfModule(plan: TestRunPlan, module: ModuleRef, is_code_of_program: bool): u32 {
    let flags: u32 = 0;
    if (TestRunPlan.has(plan.has_read_only_builtins.items, module)) flags |= MODULE_FLAG_HAS_READ_ONLY_BUILTINS;
    if (TestRunPlan.has(plan.rejects_uncompiled_code.items, module)) flags |= MODULE_FLAG_REJECTS_UNCOMPILED_CODE;
    if (TestRunPlan.has(plan.is_changed_on_disk_by_run.items, module) && is_code_of_program) flags |= MODULE_FLAG_IS_CHANGED_ON_DISK_BY_RUN;
    if (module.kind == .File && TestRunPlan.has(plan.is_reloadable_commonjs.items, module)) flags |= MODULE_FLAG_IS_RELOADABLE;
    return flags;
}

pub struct RunContents {
    whose: std.array_list.Managed(WhoseFile),
    rejects_uncompiled_code: std.array_list.Managed(bool),
    importers: std.array_list.Managed(files_of_run.ImporterPair),
    spies_under_any_name: bool = false,
    names_spied: std.array_list.Managed(Atom),
    modules_replaced_in_text: std.array_list.Managed(Atom),
    exports_spied_in_text: std.array_list.Managed(AtomPair),
    mocks_any_module: bool = false,
    loader_functions_answer_requires: bool = false,
    preloads: std.array_list.Managed(FileId),
    names_added: std.array_list.Managed(BuiltinAtomPair),
    members_written_as_reads: std.array_list.Managed(u32),
    loads: LoadsOfRun,
    test_files: std.array_list.Managed(FileId),
    counts: CountsOfScan,

    static fn init(allocator: std.mem.Allocator): RunContents {
        return RunContents{
            whose: std.array_list.Managed(WhoseFile).init(allocator),
            rejects_uncompiled_code: std.array_list.Managed(bool).init(allocator),
            importers: std.array_list.Managed(files_of_run.ImporterPair).init(allocator),
            names_spied: std.array_list.Managed(Atom).init(allocator),
            modules_replaced_in_text: std.array_list.Managed(Atom).init(allocator),
            exports_spied_in_text: std.array_list.Managed(AtomPair).init(allocator),
            preloads: std.array_list.Managed(FileId).init(allocator),
            names_added: std.array_list.Managed(BuiltinAtomPair).init(allocator),
            members_written_as_reads: std.array_list.Managed(u32).init(allocator),
            loads: LoadsOfRun.init(allocator),
            test_files: std.array_list.Managed(FileId).init(allocator),
            counts: CountsOfScan.default(),
        };
    }

    ~init() {
        _.whose.deinit();
        _.rejects_uncompiled_code.deinit();
        for (*ip of _.importers.items) ip.~init();
        _.importers.deinit();
        _.names_spied.deinit();
        _.modules_replaced_in_text.deinit();
        _.exports_spied_in_text.deinit();
        _.preloads.deinit();
        _.names_added.deinit();
        _.members_written_as_reads.deinit();
        _.loads.~init();
        _.test_files.deinit();
    }

    fn takeWhatTextsDo(*_, found: FoundInTexts)! {
        _.names_spied.appendSlice(found.names_spied.items)?;
        _.modules_replaced_in_text.appendSlice(found.modules_replaced.items)?;
        for (p of found.exports_spied.items) {
            _.exports_spied_in_text.append(AtomPair{ first: p.first, second: p.second })?;
        }
        if (@intFromEnum(found.left_open) >= @intFromEnum(LeftOpenByText.SpiesUnderAnyName)) {
            _.spies_under_any_name = true;
        }
        if (@intFromEnum(found.left_open) >= @intFromEnum(LeftOpenByText.MocksOfAnyModule)) {
            _.mocks_any_module = true;
        }
    }

    fn isReplacedInText(atom_bytes: []const []const u8, path: []const u8): bool {
        for (mod_atom of _.modules_replaced_in_text.items) {
            const bytes = if (mod_atom < atom_bytes.len) atom_bytes[mod_atom] else "";
            if (texts.endsWithModuleInText(path, bytes)) return true;
        }
        return false;
    }

    fn namesSpiedInTextOn(
        allocator: std.mem.Allocator,
        atom_bytes: []const []const u8,
        path: []const u8,
    ): std.array_list.Managed(Atom)! {
        let out = std.array_list.Managed(Atom).init(allocator);
        for (p of _.exports_spied_in_text.items) {
            const mod_bytes = if (p.first < atom_bytes.len) atom_bytes[p.first] else "";
            if (texts.endsWithModuleInText(path, mod_bytes)) out.append(p.second)?;
        }
        return move out;
    }

    fn planOfFiles(allocator: std.mem.Allocator): TestRunPlan! {
        let plan = TestRunPlan.init(allocator);
        plan.is_test_file.appendNTimes(false, _.whose.items.len)?;
        for (f of _.test_files.items) {
            if (f < plan.is_test_file.items.len) plan.is_test_file.items[f] = true;
        }
        for (w of _.whose.items) {
            plan.has_read_only_builtins.append(w == .OfProduct)?;
        }
        plan.rejects_uncompiled_code.appendSlice(_.rejects_uncompiled_code.items)?;
        return move plan;
    }
}

const FOLDED_BY_IN_EVERY_RUN: [4]BuiltinId = [
    .Symbol, .SymbolFor, .ObjectDefineProperty, .ObjectDefineProperties,
];

fn isFoldedByInEveryRun(place: BuiltinId): bool {
    const canon = builtins_table.canonical_id(place);
    for (b of FOLDED_BY_IN_EVERY_RUN) { if (b == canon) return true; }
    return false;
}

pub fn mayBeReplacedByTests(place: BuiltinId): bool {
    const entry = builtins_table.entry(place);
    if (entry.mutability != .AlwaysLocked || entry.scope != .Realm) return false;
    if (builtins_table.has_flag(place, builtins_table.BuiltinFlags.IS_COMPILER_HELPER)) return false;
    if (builtins_table.canonical_id(place) == .Bun) return false;
    return switch (entry.kind) {
        .Function, .Method, .Accessor, .DataProperty => entry.holder != null,
        .Constructor, .Namespace => if (h := entry.holder) builtins_table.has_flag(h, builtins_table.BuiltinFlags.IS_GLOBAL_OBJECT) else false,
        .Prototype, .Constant, .NativeBinding => false,
    };
}

pub fn listMembersWrittenAsReads(
    allocator: std.mem.Allocator,
    replaced: []const u32,
): std.array_list.Managed(u32)! {
    const total = @intFromEnum(BuiltinId.COUNT);
    let is_listed = std.array_list.Managed(bool).init(allocator);
    defer is_listed.deinit();
    is_listed.appendNTimes(false, total)?;
    for (num of replaced) {
        if (num < total) is_listed.items[num] = true;
    }
    let idx: u32 = 0;
    while (idx < total) : (idx += 1) {
        const place = BuiltinId.from_wire(idx) ?? continue;
        if (isFoldedByInEveryRun(place) || !mayBeReplacedByTests(place)) continue;
        is_listed.items[place.to_wire()] = true;
        const canon = builtins_table.canonical_id(place);
        is_listed.items[canon.to_wire()] = true;
        for (member of builtins_table.members(canon)) {
            if (builtins_table.entry(member).kind == .Prototype) {
                is_listed.items[member.to_wire()] = true;
                is_listed.items[builtins_table.canonical_id(member).to_wire()] = true;
            }
        }
    }
    let out = std.array_list.Managed(u32).init(allocator);
    idx = 0;
    while (idx < total) : (idx += 1) {
        if (is_listed.items[idx]) out.append(idx)?;
    }
    return move out;
}

pub fn fixWhatEveryRunFoldsBy(replaced: []const u32, fixed_out: *std.array_list.Managed(BuiltinId))! {
    for (place of FOLDED_BY_IN_EVERY_RUN) {
        const wire = place.to_wire();
        let found = false;
        for (r of replaced) { if (r == wire) { found = true; break; } }
        if (!found) fixed_out.append(place)?;
    }
}

pub fn fixPlacesOnTheWay(locked_builtins: []const BuiltinId, fixed_out: *std.array_list.Managed(BuiltinId))! {
    for (b of locked_builtins) {
        let place = b;
        while (holder := builtins_table.entry(place).holder) {
            if (mayBeReplacedByTests(place)) fixed_out.append(place)?;
            place = builtins_table.canonical_id(holder);
        }
    }
}

pub struct ParsedSourceSummary {
    runs_unseen_code: bool = false,
    has_query_file: bool = false,
    has_missing_files_at_build: bool = false,
    starts_worker_out_of_sight: bool = false,
    loads_by_unknown_path: bool = false,
    loads_by_unknown_name: bool = false,
    hands_on_loader_of_paths: bool = false,
    hands_mock_on: bool = false,
    hands_spy_on: bool = false,
    stores_loader_functions: bool = false,
    loads_unknown_modules: bool = false,
    spy_calls_len: usize = 0,
    replaced_members: []const BuiltinId = "",
    of_run: *const FileOfRun? = null,
    import_sites: []const ImportSiteSummary = "",
}

pub fn runsUnseenCodeWithoutRequire(source: ParsedSourceSummary): bool {
    return source.runs_unseen_code || source.has_query_file || source.has_missing_files_at_build || source.starts_worker_out_of_sight;
}

pub fn runsUnseenCode(source: ParsedSourceSummary): bool {
    return runsUnseenCodeWithoutRequire(source) || source.loads_by_unknown_path || source.hands_on_loader_of_paths;
}

struct MockCounts {
    spelled: usize = 0,
    mocks_unspelled_module: bool = false,
}

fn countModulesMocked(sites: []const ImportSiteSummary): MockCounts {
    let out = MockCounts{};
    for (site of sites) {
        if (!site.is_mock_module || site.is_dead) continue;
        out.spelled += site.constant_specifier_atoms.len;
        if (site.has_non_constant_specifier) out.mocks_unspelled_module = true;
    }
    return out;
}

struct TextsThatCount {
    counts: std.array_list.Managed(bool),
    files_read: usize = 0,
    runners: usize = 0,
    runners_beside_all: usize = 0,

    ~init() { _.counts.deinit(); }
}

fn settleTextsWritten(
    allocator: std.mem.Allocator,
    files: files_of_run.RunFilesView,
    sources: []const ParsedSourceSummary?,
    whose: []const WhoseFile,
): TextsThatCount! {
    const count = files.modules.len;
    let stops = std.array_list.Managed(bool).init(allocator);
    defer stops.deinit();
    stops.appendNTimes(true, count)?;
    let read = std.array_list.Managed(FileId).init(allocator);
    defer read.deinit();
    for (f of files.compiled_files) {
        if (f < count && whose[f] != .OfProduct) {
            stops.items[f] = false;
            read.append(f)?;
        }
    }
    let referrers = std.array_list.Managed(std.array_list.Managed(FileId)).init(allocator);
    defer {
        for (*r of referrers.items) r.deinit();
        referrers.deinit();
    }
    let i: usize = 0;
    while (i < count) : (i += 1) referrers.append(std.array_list.Managed(FileId).init(allocator))?;
    for (f of read.items) {
        for (loaded of files.modules[f].code_edges) {
            if (loaded < count && !stops.items[loaded]) referrers.items[loaded].append(f)?;
        }
    }
    let runners = std.array_list.Managed(FileId).init(allocator);
    defer runners.deinit();
    for (f of read.items) {
        const is_runner = if (f < sources.len) (if (s := sources[f]) runsUnseenCode(s) else true) else true;
        if (is_runner) runners.append(f)?;
    }
    let comes_to_runner = std.array_list.Managed(bool).init(allocator);
    defer comes_to_runner.deinit();
    comes_to_runner.appendNTimes(false, count)?;
    let pending = std.array_list.Managed(FileId).init(allocator);
    defer pending.deinit();
    for (r of runners.items) {
        if (!comes_to_runner.items[r]) {
            comes_to_runner.items[r] = true;
            pending.append(r)?;
        }
    }
    while (f := pending.pop()) {
        for (referrer of referrers.items[f].items) {
            if (!comes_to_runner.items[referrer]) {
                comes_to_runner.items[referrer] = true;
                pending.append(referrer)?;
            }
        }
    }
    let listed = files_of_run.findFilesListedByRunner(allocator, files)?;
    let running = std.array_list.Managed(FileId).init(allocator);
    defer running.deinit();
    for (tf of listed.test_files.items) {
        if (tf < count && comes_to_runner.items[tf]) running.append(tf)?;
    }
    let counts = files_of_run.findFilesLoadedFrom(allocator, files, running.items, stops.items)?;
    let reached_by_tests = files_of_run.findFilesLoadedFrom(allocator, files, listed.test_files.items, stops.items)?;
    defer reached_by_tests.deinit();
    let runners_beside_all: usize = 0;
    for (r of runners.items) {
        if (!reached_by_tests.items[r]) runners_beside_all += 1;
    }
    const every_text_counts = runners_beside_all > 0 || !files.only_tests_load_code_from_disk;
    for (f of read.items) {
        if (every_text_counts || (!reached_by_tests.items[f] && runners.items.len > 0)) {
            counts.items[f] = true;
        }
    }
    return TextsThatCount{
        counts: move counts,
        files_read: read.items.len,
        runners: runners.items.len,
        runners_beside_all: runners_beside_all,
    };
}

fn builtinIdLessThan(_: void, a: BuiltinId, b: BuiltinId): bool { return @intFromEnum(a) < @intFromEnum(b); }
fn fileIdLessThan(_: void, a: FileId, b: FileId): bool { return a < b; }

fn sortAtomsByBytes(atoms: *std.array_list.Managed(Atom), atom_bytes: []const []const u8) {
    let i: usize = 1;
    while (i < atoms.items.len) : (i += 1) {
        const key = atoms.items[i];
        const key_b = if (key < atom_bytes.len) atom_bytes[key] else "";
        let j = i;
        while (j > 0) : (j -= 1) {
            const prev = atoms.items[j - 1];
            const prev_b = if (prev < atom_bytes.len) atom_bytes[prev] else "";
            if (std.mem.order(u8, prev_b, key_b) != .gt) break;
            atoms.items[j] = prev;
        }
        atoms.items[j] = key;
    }
    if (atoms.items.len > 1) {
        let w: usize = 1;
        let r: usize = 1;
        while (r < atoms.items.len) : (r += 1) {
            if (atoms.items[r] != atoms.items[w - 1]) {
                atoms.items[w] = atoms.items[r];
                w += 1;
            }
        }
        atoms.items.len = w;
    }
}

fn isNewMemberName(holder: BuiltinId, name_bytes: []const u8): bool {
    const bn = builtins_table.find_name(name_bytes) ?? return true;
    const lookup = builtins_table.member(holder, bn);
    return switch (lookup) {
        .Found => false,
        else => true,
    };
}

pub fn listNamesAdded(
    allocator: std.mem.Allocator,
    holders: *std.array_list.Managed(BuiltinId),
    names: *std.array_list.Managed(Atom),
    atom_bytes: []const []const u8,
): std.array_list.Managed(BuiltinAtomPair)! {
    std.mem.sort(BuiltinId, holders.items, {}, builtinIdLessThan);
    if (holders.items.len > 1) {
        let w: usize = 1; let r: usize = 1;
        while (r < holders.items.len) : (r += 1) {
            if (holders.items[r] != holders.items[w - 1]) { holders.items[w] = holders.items[r]; w += 1; }
        }
        holders.items.len = w;
    }
    if (holders.items.len == 0) return std.array_list.Managed(BuiltinAtomPair).init(allocator);
    sortAtomsByBytes(names, atom_bytes);
    let added = std.array_list.Managed(BuiltinAtomPair).init(allocator);
    for (holder of holders.items) {
        for (nm of names.items) {
            const b = if (nm < atom_bytes.len) atom_bytes[nm] else "";
            if (isNewMemberName(holder, b)) added.append(BuiltinAtomPair{ holder: holder, name: nm })?;
        }
    }
    return move added;
}

pub fn listNamesThatTestsMayAdd(
    allocator: std.mem.Allocator,
    compiled_files: []const FileId,
    sources: []const ParsedSourceSummary?,
    whose: []const WhoseFile,
    atom_bytes: []const []const u8,
): std.array_list.Managed(BuiltinAtomPair)! {
    let holders = std.array_list.Managed(BuiltinId).init(allocator);
    defer holders.deinit();
    let names_stored = std.array_list.Managed(Atom).init(allocator);
    defer names_stored.deinit();
    let above_literals = std.array_list.Managed(BuiltinAtomPair).init(allocator);
    defer above_literals.deinit();
    for (f of compiled_files) {
        if (f >= whose.len || whose[f] != .OfTests || f >= sources.len) continue;
        const src = sources[f] ?? continue;
        const of_run = src.of_run ?? continue;
        holders.appendSlice(of_run.closed_holders_out_of_sight.items)?;
        names_stored.appendSlice(of_run.names_stored_on_unknown_objects.items)?;
        above_literals.appendSlice(of_run.names_stored_above_literals.items)?;
    }
    let added = listNamesAdded(allocator, *holders, *names_stored, atom_bytes)?;
    for (ab of above_literals.items) {
        const b = if (ab.name < atom_bytes.len) atom_bytes[ab.name] else "";
        if (!isNewMemberName(ab.holder, b)) continue;
        let exists = false;
        for (ex of added.items) {
            if (ex.holder == ab.holder && ex.name == ab.name) { exists = true; break; }
        }
        if (!exists) added.append(ab)?;
    }
    return move added;
}

pub struct CollectRunInput {
    files: files_of_run.RunFilesView = files_of_run.RunFilesView{},
    sources: []const ParsedSourceSummary? = "",
    helper_records: []const names_from_outside.HelperFileRecord = "",
    loads_ctx: loads_mod.RunFilesContext = loads_mod.RunFilesContext{},
    replaced_builtins: []const u32 = "",
    atom_bytes: []const []const u8 = "",
}

pub fn collectRunContents(
    allocator: std.mem.Allocator,
    input: CollectRunInput,
    whose_files: files_of_run.WhoseFiles,
): RunContents! {
    const start_ns = std.time.nanoTimestamp();
    let texts_written = settleTextsWritten(allocator, input.files, input.sources, whose_files.whose.items)?;
    let listed = files_of_run.findFilesListedByRunner(allocator, input.files)?;
    let run = RunContents.init(allocator);
    run.whose.appendSlice(whose_files.whose.items)?;
    run.rejects_uncompiled_code.appendSlice(whose_files.rejects_uncompiled_code.items)?;
    for (ip of whose_files.importers.items) {
        run.importers.append(files_of_run.ImporterPair{
            file: files_of_run.cloneBytes(allocator, ip.file.items)?,
            importer: files_of_run.cloneBytes(allocator, ip.importer.items)?,
        })?;
    }
    let members_list = listMembersWrittenAsReads(allocator, input.replaced_builtins)?;
    defer members_list.deinit();
    run.members_written_as_reads.appendSlice(members_list.items)?;
    run.preloads.appendSlice(listed.preloads.items)?;
    let collected_loads = loads_mod.collectLoadsOfRun(allocator, input.loads_ctx)?;
    run.loads.~init();
    run.loads = move collected_loads;
    run.test_files.appendSlice(listed.test_files.items)?;

    let counts = CountsOfScan{
        files_at_start: texts_written.files_read,
        files_beside: if (input.files.compiled_files.len >= texts_written.files_read) input.files.compiled_files.len - texts_written.files_read else 0,
        builtins: input.replaced_builtins.len,
        files_read: texts_written.files_read,
        runners: texts_written.runners,
        runners_beside_all: texts_written.runners_beside_all,
    };
    let helpers = std.array_list.Managed(FileId).init(allocator);
    defer helpers.deinit();

    for (file of input.files.compiled_files) {
        if (file >= input.sources.len || input.sources[file] == null) {
            run.spies_under_any_name = true;
            run.mocks_any_module = true;
            continue;
        }
        const source = input.sources[file].?;
        if (source.of_run == null) {
            run.spies_under_any_name = true;
            run.mocks_any_module = true;
            continue;
        }
        const of_run = source.of_run.?;
        if (of_run.spies_under_names_from_outside) helpers.append(file)?;
        if (of_run.spies_under_names_that_nobody_reads) run.spies_under_any_name = true;
        run.names_spied.appendSlice(of_run.names_of_spies_read.items)?;
        const whose = run.whose.items[file];
        const path = input.files.moduleName(file);
        if (of_run.spies_under_names_that_nobody_reads) {
            report.sayFileLeavesOpen(allocator, path, report.FileLeavesOpen.spiesUnderNamesFromOutside(0));
        }
        const mc = countModulesMocked(source.import_sites);
        const mocks_unspelled = mc.mocks_unspelled_module || source.hands_mock_on;
        const is_in_pkg = files_of_run.isInNodeModules(path);
        counts.modules += mc.spelled;
        counts.exports += source.spy_calls_len;
        if (mocks_unspelled) counts.mocks_any_module = true;
        if (source.hands_spy_on) counts.spies_on_objects_from_somewhere = true;
        if (is_in_pkg) {
            report.sayPackageTakesFromTestRunner(allocator, path, mocks_unspelled, source.hands_spy_on || of_run.spies_under_names_from_outside);
        }
        if (source.hands_spy_on) report.sayFileLeavesOpen(allocator, path, report.FileLeavesOpen.letsSpyOnGo());
        if (source.stores_loader_functions) report.sayFileLeavesOpen(allocator, path, report.FileLeavesOpen.mayStoreLoaderFunction());
        const hands_on_unspelled = whose != .OfProduct && (source.loads_by_unknown_name || source.loads_by_unknown_path || source.loads_unknown_modules);
        if (hands_on_unspelled) counts.hands_on_any_module = true;
        if (mocks_unspelled && !is_in_pkg) {
            report.sayFileLeavesOpen(allocator, path, report.FileLeavesOpen.mocksUnspelledModule());
        } else if (hands_on_unspelled) {
            report.sayFileLeavesOpen(allocator, path, report.FileLeavesOpen.handsOnUnspelledModule());
        }
        if (whose != .OfProduct) report.sayWhatFileReplaces(allocator, path, source.replaced_members);
        if (whose != .OfTests) continue;
        if (of_run.evaluates_unknown_text_among_its_names) run.spies_under_any_name = true;
        const max_open = texts.maxLeftOpen(of_run.in_texts_written.left_open, of_run.in_texts_handed_on.left_open);
        if (max_open != .Nothing) {
            report.sayFileLeavesOpen(allocator, path, report.FileLeavesOpen.holdsTextThatSpies(source.loads_by_unknown_path || source.hands_on_loader_of_paths));
        }
        run.takeWhatTextsDo(of_run.in_texts_handed_on)?;
        const holds_text = of_run.in_texts_written.left_open != .Nothing ||
            of_run.in_texts_written.names_spied.items.len > 0 ||
            of_run.in_texts_written.modules_replaced.items.len > 0 ||
            of_run.in_texts_written.exports_spied.items.len > 0;
        if (texts_written.counts.items[file]) {
            run.takeWhatTextsDo(of_run.in_texts_written)?;
        } else if (holds_text) {
            counts.texts_left_out += 1;
        }
    }

    std.mem.sort(FileId, helpers.items, {}, fileIdLessThan);
    let of_helpers = names_from_outside.settleNamesOfHelpers(allocator, input.helper_records, input.files.compiled_files, helpers.items)?;
    run.names_spied.appendSlice(of_helpers.names.items)?;
    let hi: usize = 0;
    for (helper of helpers.items) {
        const tp = if (hi < of_helpers.texts_passed.items.len) of_helpers.texts_passed.items[hi] else 0;
        report.sayFileLeavesOpen(allocator, input.files.moduleName(helper), report.FileLeavesOpen.spiesUnderNamesFromOutside(tp));
        if (tp == 0) run.spies_under_any_name = true;
        hi += 1;
    }
    sortAtomsByBytes(*run.names_spied, input.atom_bytes);
    sortAtomsByBytes(*run.modules_replaced_in_text, input.atom_bytes);
    let added = listNamesThatTestsMayAdd(allocator, input.files.compiled_files, input.sources, run.whose.items, input.atom_bytes)?;
    defer added.deinit();
    run.names_added.appendSlice(added.items)?;
    counts.names_added = run.names_added.items.len;
    counts.handed_on = run.names_spied.items.len;
    if (run.mocks_any_module) counts.mocks_any_module = true;
    if (run.spies_under_any_name) counts.spies_on_objects_from_somewhere = true;
    const elapsed_ns = std.time.nanoTimestamp() - start_ns;
    counts.milliseconds = if (elapsed_ns > 0) @intCast(@divTrunc(elapsed_ns, 1_000_000)) else 0;
    run.counts = counts;
    report.sayScan(allocator, run.counts);
    return move run;
}
