// Source: bun-v1.5.0 src/aot/modules/module_set.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import load_proj from "../load/project.cp";
import load_sources from "../load/sources.cp";
import mod_interop from "./interop.cp";

pub const RuntimeModule = builtins_id.RuntimeModule;
pub const FileId = load_proj.FileId;
pub const SourceKind = load_sources.SourceKind;
pub const Interop = mod_interop.Interop;
pub const ModuleKind = mod_interop.ModuleKind;
pub const RequireResult = mod_interop.RequireResult;
pub const ExternalKind = mod_interop.ExternalKind;
pub const FileRole = mod_interop.FileRole;
pub const Atom = u32;
pub const FnId = u32;
pub enum Loader: u8 {
    Js = 0, Jsx = 1, Ts = 2, Tsx = 3, Json = 4, Jsonc = 5, Toml = 6, Yaml = 7,
    Text = 8, Md = 9, Css = 10, File = 11, Wasm = 12, Sqlite = 13, SqliteEmbedded = 14, Other = 15,
    fn isCss(): bool { return _ == .Css; }
    fn parsesAsData(): bool { return _ == .Json || _ == .Jsonc || _ == .Toml || _ == .Yaml; }
}

pub enum ImportTypeKind: u8 { None = 0, Json = 1, HostDefined = 2, }
pub enum EntryPointKind: u8 { Program = 0, Library = 1, Test = 2, }
pub struct EntryPointInfo { file: FileId, kind: EntryPointKind, }
pub struct InnerRef { file: FileId, callback: FnId, }
pub struct ExternalRef { importer: FileId, specifier: Atom, type_attribute: Loader?, }
pub union(enum) ModuleRef {
    File: FileId,
    Inner: InnerRef,
    Facade: FileId,
    Check: FileId,
    Runtime: RuntimeModule,
    External: ExternalRef,
    fn eql(other: ModuleRef): bool { return std.meta.eql(_, other); }
}

pub struct ExternalKindEntry { importer: FileId, specifier: Atom, kind: ExternalKind, }
fn lessThanExternalKind(ctx: void, a: ExternalKindEntry, b: ExternalKindEntry): bool {
    * = ctx;
    if (a.importer != b.importer) return a.importer < b.importer;
    return a.specifier < b.specifier;
}

pub struct LeftToLoaderEntry { importer: FileId, specifier: Atom, type_attribute: Loader?, target: FileId, }
fn loaderOptOrder(a: Loader?, b: Loader?): std.math.Order {
    const av: u16 = if (x := a) ((x as u16) + 1) else 0;
    const bv: u16 = if (x := b) ((x as u16) + 1) else 0;
    return std.math.order(av, bv);
}

fn compareLeftKey(a: LeftToLoaderEntry, b: LeftToLoaderEntry): std.math.Order {
    if (a.importer != b.importer) return std.math.order(a.importer, b.importer);
    if (a.specifier != b.specifier) return std.math.order(a.specifier, b.specifier);
    return loaderOptOrder(a.type_attribute, b.type_attribute);
}

fn lessThanLeftToLoader(ctx: void, a: LeftToLoaderEntry, b: LeftToLoaderEntry): bool {
    * = ctx;
    const ord = compareLeftKey(a, b);
    if (ord != .eq) return ord == .lt;
    return a.target < b.target;
}

pub struct FilePair { first: FileId, second: FileId, }
pub struct SiblingForm { file: FileId, other: FileId, kind: ImportTypeKind, }
fn lessThanSiblingForm(ctx: void, a: SiblingForm, b: SiblingForm): bool {
    * = ctx;
    if (a.file != b.file) return a.file < b.file;
    return a.other < b.other;
}

pub struct PathFilePair { path: []const u8, file: FileId, }
fn lessThanPathFilePair(ctx: void, a: PathFilePair, b: PathFilePair): bool {
    * = ctx;
    const ord = std.mem.order(u8, a.path, b.path);
    if (ord != .eq) return ord == .lt;
    return a.file < b.file;
}

fn lessThanPathSlice(ctx: void, a: []const u8, b: []const u8): bool {
    * = ctx;
    return std.mem.order(u8, a, b) == .lt;
}

fn lessThanFileId(ctx: void, a: FileId, b: FileId): bool {
    * = ctx;
    return a < b;
}

fn lessThanInnerRef(ctx: void, a: InnerRef, b: InnerRef): bool {
    * = ctx;
    if (a.file != b.file) return a.file < b.file;
    return a.callback < b.callback;
}

pub enum ImportSiteKindTag: u8 {
    Import = 0, ExportFrom = 1, ExportStar = 2, ImportCall = 3, ImportByTestRunner = 4,
    ImportEquals = 5, Require = 6, ImportMetaRequire = 7, RequireByTestRunner = 8, Other = 9,
}

pub struct SiteRange { start: u32, end: u32, }
pub union(enum) ScannedSite { Module: ModuleRef, Candidates: SiteRange, AllModules: void, Unresolved: void, Erased: void, }
pub struct ScanExternal { specifier: Atom, kind: ExternalKind, }
pub struct ScanLeftEntry { site: u32, file: FileId, }
pub struct FileScanView {
    interop: Interop,
    sites: []const ScannedSite,
    candidates: []const ModuleRef,
    spellings: []const ModuleRef,
    externals: []const ScanExternal,
    left_to_loader: []const ScanLeftEntry,
}

pub struct ImportSiteView { kind: ImportSiteKindTag, is_linked_by_bundler: bool, }
pub struct CacheCheckInfo {
    reaches_module_cache: bool,
    loses_sight_of_module_cache: bool,
    resets_modules: bool,
    has_keys_taken_out: bool,
    has_places_handing_on: bool,
    evaluator_comes_out: bool,
}

pub struct ModuleSetInputView {
    ctx: *!?,
    file_count: usize,
    compiled_files: []const FileId,
    entry_points: []const EntryPointInfo,
    external_packages: []const []const u8,
    runs_in_place: bool,
    runs_tests: bool,
    files_are_named_out_of_sight: bool,
    hands_on_any_module: bool,
    scan_of_fn: *const fn (*!?, FileId): FileScanView,
    file_interop_fn: *const fn (*!?, FileId): Interop,
    source_kind_fn: *const fn (*!?, FileId): SourceKind,
    public_path_fn: *const fn (*!?, FileId): []const u8,
    module_path_fn: *const fn (*!?, FileId): []const u8,
    parsed_loader_fn: *const fn (*!?, FileId): Loader?,
    has_query_fn: *const fn (*!?, FileId): bool,
    host_loader_kind_fn: *const fn (*!?, FileId): ImportTypeKind,
    loader_named_by_path_fn: *const fn (*!?, []const u8): bool,
    import_sites_fn: *const fn (*!?, FileId): []const ImportSiteView,
    code_answer_file_fn: *const fn (*!?, FileId, usize): FileId?,
    intern_atom_fn: *const fn (*!?, []const u8): Atom,
    compare_modules_fn: *const fn (*!?, ModuleRef, ModuleRef): std.math.Order,
    cache_check_fn: *const fn (*!?, FileId): CacheCheckInfo?,
}

fn findFilePairStart(items: []const FilePair, file: FileId): usize {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (items[mid].first < file) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}

fn findPathFileStart(items: []const PathFilePair, path: []const u8): usize {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (std.mem.order(u8, items[mid].path, path) == .lt) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}

pub struct ModuleSet {
    allocator: std.mem.Allocator,
    compiled_files: std.array_list.Managed(FileId),
    record_files: std.array_list.Managed(FileId),
    other_modules: std.array_list.Managed(ModuleRef),
    external_kinds: std.array_list.Managed(ExternalKindEntry),
    runs_code_out_of_sight: bool,
    left_to_loader: std.array_list.Managed(LeftToLoaderEntry),
    inner_modules: std.array_list.Managed(InnerRef),
    may_be_reevaluated: std.array_list.Managed(bool),
    reloadable_commonjs_files: std.array_list.Managed(FileId),
    interops: std.array_list.Managed(Interop?),
    forms: std.array_list.Managed(FilePair),
    forms_require_checks_first: std.array_list.Managed(FilePair),
    folders_of_databases: std.array_list.Managed(FileId),
    sibling_forms: std.array_list.Managed(SiblingForm),
    ~init() {
        _.compiled_files.deinit();
        _.record_files.deinit();
        _.other_modules.deinit();
        _.external_kinds.deinit();
        _.left_to_loader.deinit();
        _.inner_modules.deinit();
        _.may_be_reevaluated.deinit();
        _.reloadable_commonjs_files.deinit();
        _.interops.deinit();
        _.forms.deinit();
        _.forms_require_checks_first.deinit();
        _.folders_of_databases.deinit();
        _.sibling_forms.deinit();
    }
    static fn withKindsAlone(allocator: std.mem.Allocator, view: *const ModuleSetInputView): ModuleSet! {
        let compiled_files = std.array_list.Managed(FileId).init(allocator);
        errdefer compiled_files.deinit();
        compiled_files.appendSlice(view.compiled_files)?;
        const empty_ctx: void = undefined;
        std.sort.pdq(FileId, compiled_files.items, empty_ctx, lessThanFileId);
        let interops = std.array_list.Managed(Interop?).init(allocator);
        errdefer interops.deinit();
        interops.appendNTimes(null, view.file_count)?;
        for (file of compiled_files.items) { interops.items[file as usize] = view.scan_of_fn(view.ctx, file).interop; }
        for (importer of compiled_files.items) {
            const scan = view.scan_of_fn(view.ctx, importer);
            for (site of scan.sites) {
                switch (site) {
                    .Module mod => {
                        switch (mod) {
                            .File f => ensureRecord(view, interops.items, f),
                            .Inner, .Facade, .Check, .Runtime, .External => {},
                        }
                    },
                    .Candidates, .AllModules, .Unresolved, .Erased => {},
                }
            }
            for (cand of scan.candidates) {
                switch (cand) {
                    .File f => ensureRecord(view, interops.items, f),
                    .Inner, .Facade, .Check, .Runtime, .External => {},
                }
            }
        }
        for (ep of view.entry_points) { ensureRecord(view, interops.items, ep.file); }
        return ModuleSet{
            allocator: allocator,
            compiled_files: move compiled_files,
            record_files: std.array_list.Managed(FileId).init(allocator),
            other_modules: std.array_list.Managed(ModuleRef).init(allocator),
            external_kinds: std.array_list.Managed(ExternalKindEntry).init(allocator),
            runs_code_out_of_sight: false,
            left_to_loader: std.array_list.Managed(LeftToLoaderEntry).init(allocator),
            inner_modules: std.array_list.Managed(InnerRef).init(allocator),
            may_be_reevaluated: std.array_list.Managed(bool).init(allocator),
            reloadable_commonjs_files: std.array_list.Managed(FileId).init(allocator),
            interops: move interops,
            forms: std.array_list.Managed(FilePair).init(allocator),
            forms_require_checks_first: std.array_list.Managed(FilePair).init(allocator),
            folders_of_databases: std.array_list.Managed(FileId).init(allocator),
            sibling_forms: std.array_list.Managed(SiblingForm).init(allocator),
        };
    }
    fn interop(module: ModuleRef): Interop {
        return switch (module) {
            .File f => _.interops.items[f as usize].?,
            .Inner => Interop.INNER_MODULE,
            .Facade, .Check => Interop.ES_MODULE,
            .Runtime => Interop.RUNTIME,
            .External ext => Interop.ofExternal(_.externalKind(ext.importer, ext.specifier)),
        };
    }
    fn findCommonJsFile(module: ModuleRef): FileId? {
        return switch (module) {
            .File f => if (_.interop(module).kind == .CommonJs) f else null,
            .Inner, .Facade, .Check, .Runtime, .External => null,
        };
    }
    fn formsOf(module: ModuleRef): []const FilePair {
        const file: FileId = switch (module) { .File f => f, .Inner, .Facade, .Check, .Runtime, .External => return [], };
        const lo = findFilePairStart(_.forms.items, file);
        let end = lo;
        while (end < _.forms.items.len && _.forms.items[end].first == file) : (end += 1) {}
        return _.forms.items[lo..end];
    }
    fn hasSiblingForms(): bool { return _.sibling_forms.items.len > 0; }
    fn looksForFormsFirst(module: ModuleRef): bool {
        const file: FileId = switch (module) { .File f => f, .Inner, .Facade, .Check, .Runtime, .External => return false, };
        const lo = findFilePairStart(_.forms_require_checks_first.items, file);
        return lo < _.forms_require_checks_first.items.len && _.forms_require_checks_first.items[lo].first == file;
    }
    fn siblingFormsSlice(module: ModuleRef): []const SiblingForm {
        const file: FileId = switch (module) { .File f => f, .Inner, .Facade, .Check, .Runtime, .External => return [], };
        let lo: usize = 0;
        let hi: usize = _.sibling_forms.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.sibling_forms.items[mid].file < file) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        let end = lo;
        while (end < _.sibling_forms.items.len && _.sibling_forms.items[end].file == file) : (end += 1) {}
        return _.sibling_forms.items[lo..end];
    }
    fn tableFile(module: ModuleRef): FileId? {
        return switch (module) {
            .File f => if (_.interop(module).hasExportTable()) f else null,
            .Inner, .Facade, .Check, .Runtime, .External => null,
        };
    }
    fn setInnerModules(*_, run_again: []const ModuleRef, callbacks: []const InnerRef)! {
        for (mod of run_again) {
            switch (mod) {
                .File f => {
                    if ((f as usize) < _.may_be_reevaluated.items.len) { _.may_be_reevaluated.items[f as usize] = true; }
                },
                .Inner, .Facade, .Check, .Runtime, .External => {},
            }
        }
        _.inner_modules.items.len = 0;
        _.inner_modules.appendSlice(callbacks)?;
        const empty_ctx: void = undefined;
        std.sort.pdq(InnerRef, _.inner_modules.items, empty_ctx, lessThanInnerRef);
    }
    fn mayBeReevaluated(file: FileId): bool { return _.may_be_reevaluated.items[file as usize]; }
    fn innerModulePosition(file: FileId, callback: FnId): usize? {
        let lo: usize = 0;
        let hi: usize = _.inner_modules.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.inner_modules.items[mid];
            if (cur.file < file || (cur.file == file && cur.callback < callback)) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        if (lo < _.inner_modules.items.len) {
            const cur = _.inner_modules.items[lo];
            if (cur.file == file && cur.callback == callback) return lo;
        }
        return null;
    }
    fn isUncompiledCode(module: ModuleRef): bool {
        return switch (module) {
            .External ext => _.externalKind(ext.importer, ext.specifier) == .UncompiledCode,
            .File, .Inner, .Facade, .Check, .Runtime => false,
        };
    }
    fn moduleBehind(module: ModuleRef): ModuleRef {
        const ext: ExternalRef = switch (module) { .External e => e, .File, .Inner, .Facade, .Check, .Runtime => return module, };
        const probe = LeftToLoaderEntry{ importer: ext.importer, specifier: ext.specifier, type_attribute: ext.type_attribute, target: 0, };
        let lo: usize = 0;
        let hi: usize = _.left_to_loader.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (compareLeftKey(_.left_to_loader.items[mid], probe) == .lt) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        if (lo < _.left_to_loader.items.len && compareLeftKey(_.left_to_loader.items[lo], probe) == .eq) {
            return ModuleRef{ File: _.left_to_loader.items[lo].target };
        }
        return module;
    }
    fn externalKind(importer: FileId, specifier: Atom): ExternalKind {
        let lo: usize = 0;
        let hi: usize = _.external_kinds.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.external_kinds.items[mid];
            if (cur.importer < importer || (cur.importer == importer && cur.specifier < specifier)) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        if (lo < _.external_kinds.items.len) {
            const cur = _.external_kinds.items[lo];
            if (cur.importer == importer && cur.specifier == specifier) return cur.kind;
        }
        return .UncompiledCode;
    }
}

fn lastIndexOfByte(slice: []const u8, needle: u8): usize? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (slice[i] == needle) return i;
    }
    return null;
}

fn standsForString(view: *const ModuleSetInputView, file: FileId): bool {
    const loader = (view.parsed_loader_fn(view.ctx, file)) ?? return false;
    return loader == .Text || loader == .Md;
}

fn holdsDatabase(view: *const ModuleSetInputView, file: FileId): bool {
    const loader = (view.parsed_loader_fn(view.ctx, file)) ?? return false;
    return loader == .Sqlite || loader == .SqliteEmbedded;
}

fn isDataInterop(interops: []const Interop?, file: FileId): bool {
    if (it := interops[file as usize]) return it.kind == .Data;
    return false;
}

fn ensureRecord(view: *const ModuleSetInputView, interops: []Interop?, file: FileId) {
    if (interops[file as usize] != null) return;
    interops[file as usize] = view.file_interop_fn(view.ctx, file);
}

fn joinExternalKinds(a: ExternalKind, b: ExternalKind): ExternalKind {
    if (a == .HostValue && b == .HostValue) return .HostValue;
    return .UncompiledCode;
}

fn mergeExternalKinds(kinds: *std.array_list.Managed(ExternalKindEntry)) {
    const empty_ctx: void = undefined;
    std.sort.pdq(ExternalKindEntry, kinds.items, empty_ctx, lessThanExternalKind);
    let write_idx: usize = 0;
    for (entry of kinds.items) {
        if (write_idx > 0 && kinds.items[write_idx - 1].importer == entry.importer && kinds.items[write_idx - 1].specifier == entry.specifier) {
            kinds.items[write_idx - 1].kind = joinExternalKinds(kinds.items[write_idx - 1].kind, entry.kind);
        } else {
            kinds.items[write_idx] = entry;
            write_idx += 1;
        }
    }
    kinds.items.len = write_idx;
}

fn findForms(
    allocator: std.mem.Allocator,
    view: *const ModuleSetInputView,
    compiled_files: []const FileId,
    interops: []const Interop?,
): (std.array_list.Managed(FilePair))! {
    let forms_by_path = std.array_list.Managed(PathFilePair).init(allocator);
    defer forms_by_path.deinit();
    for (form of compiled_files) {
        if (!isDataInterop(interops, form)) continue;
        const path = view.public_path_fn(view.ctx, form);
        if (mark := lastIndexOfByte(path, '?')) {
            forms_by_path.append(PathFilePair{ path: path[0..mark], file: form })?;
        }
    }
    if (forms_by_path.items.len == 0) return std.array_list.Managed(FilePair).init(allocator);
    let forms = std.array_list.Managed(FilePair).init(allocator);
    errdefer forms.deinit();
    const empty_ctx: void = undefined;
    std.sort.pdq(PathFilePair, forms_by_path.items, empty_ctx, lessThanPathFilePair);
    for (file of compiled_files) {
        const path = view.public_path_fn(view.ctx, file);
        let k = findPathFileStart(forms_by_path.items, path);
        while (k < forms_by_path.items.len && std.mem.eql(u8, forms_by_path.items[k].path, path)) : (k += 1) {
            forms.append(FilePair{ first: file, second: forms_by_path.items[k].file })?;
        }
    }
    return move forms;
}

fn findSiblingForms(
    allocator: std.mem.Allocator,
    view: *const ModuleSetInputView,
    compiled_files: []const FileId,
    interops: []const Interop?,
): (std.array_list.Managed(SiblingForm))! {
    let typed_paths = std.array_list.Managed([]const u8).init(allocator);
    defer typed_paths.deinit();
    for (file of compiled_files) {
        if (isDataInterop(interops, file) && view.host_loader_kind_fn(view.ctx, file) != .None) {
            typed_paths.append(view.module_path_fn(view.ctx, file))?;
        }
    }
    if (typed_paths.items.len == 0) return std.array_list.Managed(SiblingForm).init(allocator);
    let siblings = std.array_list.Managed(SiblingForm).init(allocator);
    errdefer siblings.deinit();
    const empty_ctx: void = undefined;
    std.sort.pdq([]const u8, typed_paths.items, empty_ctx, lessThanPathSlice);
    let forms = std.array_list.Managed(PathFilePair).init(allocator);
    defer forms.deinit();
    for (file of compiled_files) {
        const path = view.module_path_fn(view.ctx, file);
        let lo: usize = 0;
        let hi: usize = typed_paths.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (std.mem.order(u8, typed_paths.items[mid], path) == .lt) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        if (lo < typed_paths.items.len && std.mem.eql(u8, typed_paths.items[lo], path)) {
            forms.append(PathFilePair{ path: path, file: file })?;
        }
    }
    std.sort.pdq(PathFilePair, forms.items, empty_ctx, lessThanPathFilePair);
    let i: usize = 0;
    while (i < forms.items.len) {
        let j = i + 1;
        while (j < forms.items.len && std.mem.eql(u8, forms.items[j].path, forms.items[i].path)) : (j += 1) {}
        let a = i;
        while (a < j) : (a += 1) {
            const form = forms.items[a].file;
            let b = i;
            while (b < j) : (b += 1) {
                const other = forms.items[b].file;
                if (other != form && isDataInterop(interops, other)) {
                    siblings.append(SiblingForm{ file: form, other: other, kind: view.host_loader_kind_fn(view.ctx, other), })?;
                }
            }
        }
        i = j;
    }
    std.sort.pdq(SiblingForm, siblings.items, empty_ctx, lessThanSiblingForm);
    return move siblings;
}

fn keepsEntriesOfModuleCache(view: *const ModuleSetInputView, compiled_files: []const FileId): bool {
    if (view.runs_tests || view.files_are_named_out_of_sight) return false;
    for (file of compiled_files) {
        if (view.source_kind_fn(view.ctx, file) != .Program) continue;
        const info = (view.cache_check_fn(view.ctx, file)) ?? return false;
        if (info.reaches_module_cache || info.loses_sight_of_module_cache || info.resets_modules ||
            info.has_keys_taken_out || info.has_places_handing_on || info.evaluator_comes_out) { return false; }
    }
    return true;
}

fn findModuleForms(
    allocator: std.mem.Allocator,
    view: *const ModuleSetInputView,
    compiled_files: []const FileId,
    interops: []const Interop?,
): (std.array_list.Managed(FilePair))! {
    let forms = std.array_list.Managed(PathFilePair).init(allocator);
    defer forms.deinit();
    for (form of compiled_files) {
        const is_src = if (it := interops[form as usize]) it.kind == .SourceText else false;
        if (is_src && view.host_loader_kind_fn(view.ctx, form) != .None) {
            const path = view.public_path_fn(view.ctx, form);
            if (mark := lastIndexOfByte(path, '?')) {
                forms.append(PathFilePair{ path: path[0..mark], file: form })?;
            }
        }
    }
    if (forms.items.len == 0) return std.array_list.Managed(FilePair).init(allocator);
    let out = std.array_list.Managed(FilePair).init(allocator);
    errdefer out.deinit();
    let files_by_path = std.array_list.Managed(PathFilePair).init(allocator);
    defer files_by_path.deinit();
    for (file of compiled_files) {
        const match_kind = if (it := interops[file as usize])
            (it.kind == .CommonJs || (view.runs_tests && it.kind == .SourceText))
        else
            false;
        if (match_kind) {
            files_by_path.append(PathFilePair{ path: view.public_path_fn(view.ctx, file), file: file })?;
        }
    }
    const empty_ctx: void = undefined;
    std.sort.pdq(PathFilePair, files_by_path.items, empty_ctx, lessThanPathFilePair);
    for (entry of forms.items) {
        const lo = findPathFileStart(files_by_path.items, entry.path);
        if (lo < files_by_path.items.len && std.mem.eql(u8, files_by_path.items[lo].path, entry.path)) {
            out.append(FilePair{ first: files_by_path.items[lo].file, second: entry.file })?;
        }
    }
    return move out;
}

fn findPathsThatAnswerInPlaceOfCode(
    allocator: std.mem.Allocator,
    view: *const ModuleSetInputView,
    compiled_files: []const FileId,
    interops: []Interop?,
): (std.array_list.Managed(FilePair))! {
    if (!view.runs_in_place) return std.array_list.Managed(FilePair).init(allocator);
    let out = std.array_list.Managed(FilePair).init(allocator);
    errdefer out.deinit();
    let paths = std.array_list.Managed(PathFilePair).init(allocator);
    defer paths.deinit();
    for (file of compiled_files) {
        const pl = view.parsed_loader_fn(view.ctx, file);
        const is_file_loader = pl != null && pl.? == .File;
        const p = view.public_path_fn(view.ctx, file);
        if (is_file_loader && !view.loader_named_by_path_fn(view.ctx, p)) {
            if (*it := interops[file as usize]) {
                if (it.kind == .Data) {
                    it.require_result = .NamespaceIfImported;
                    paths.append(PathFilePair{ path: p, file: file })?;
                }
            }
        }
    }
    const empty_ctx: void = undefined;
    std.sort.pdq(PathFilePair, paths.items, empty_ctx, lessThanPathFilePair);
    for (code of compiled_files) {
        const is_code = if (it := interops[code as usize]) it.kind != .Data else false;
        if (!is_code) continue;
        const p = view.public_path_fn(view.ctx, code);
        const mark = (lastIndexOfByte(p, '?')) ?? continue;
        const prefix = p[0..mark];
        const lo = findPathFileStart(paths.items, prefix);
        if (lo < paths.items.len && std.mem.eql(u8, paths.items[lo].path, prefix)) {
            out.append(FilePair{ first: code, second: paths.items[lo].file })?;
        }
    }
    return move out;
}

fn findFilesRequiredFromLoader(allocator: std.mem.Allocator, view: *const ModuleSetInputView, compiled_files: []const FileId): (std.array_list.Managed(FileId))! {
    let found = std.array_list.Managed(FileId).init(allocator);
    errdefer found.deinit();
    for (importer of compiled_files) {
        const scan = view.scan_of_fn(view.ctx, importer);
        const sites = view.import_sites_fn(view.ctx, importer);
        const n = if (sites.len < scan.sites.len) sites.len else scan.sites.len;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const k = sites[i].kind;
            const requires = k == .Require || k == .ImportMetaRequire || k == .ImportEquals;
            if (!requires) continue;
            switch (scan.sites[i]) {
                .Module mod => {
                    switch (mod) {
                        .File f => {
                            if (!sites[i].is_linked_by_bundler || view.has_query_fn(view.ctx, f)) { found.append(f)?; }
                        },
                        .Inner, .Facade, .Check, .Runtime, .External => {},
                    }
                },
                .Candidates range => {
                    let s: usize = range.start as usize;
                    const end: usize = range.end as usize;
                    while (s < end && s < scan.spellings.len) : (s += 1) {
                        switch (scan.spellings[s]) {
                            .File f => found.append(f)?,
                            .Inner, .Facade, .Check, .Runtime, .External => {},
                        }
                    }
                },
                .AllModules, .Unresolved, .Erased => {},
            }
        }
    }
    return move found;
}

fn sortCheckedFirst(items: []FilePair, view: *const ModuleSetInputView) {
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        const key_diff: u8 = if (key.second != key.first) 1 else 0;
        const key_json: u8 = if (l := view.parsed_loader_fn(view.ctx, key.second)) (if (l == .Json) 1 else 0) else 0;
        let j = i;
        while (j > 0) {
            const prev = items[j - 1];
            const prev_diff: u8 = if (prev.second != prev.first) 1 else 0;
            const prev_json: u8 = if (l := view.parsed_loader_fn(view.ctx, prev.second)) (if (l == .Json) 1 else 0) else 0;
            const less = key.first < prev.first
                || (key.first == prev.first && key_diff < prev_diff)
                || (key.first == prev.first && key_diff == prev_diff && key_json < prev_json)
                || (key.first == prev.first && key_diff == prev_diff && key_json == prev_json && key.second < prev.second);
            if (!less) break;
            items[j] = prev;
            j -= 1;
        }
        items[j] = key;
    }
}

fn answerRequireWithWhatLoaderHolds(
    allocator: std.mem.Allocator,
    view: *const ModuleSetInputView,
    compiled_files: []const FileId,
    forms: []const FilePair,
    interops: []Interop?,
    runs_code_out_of_sight: bool,
): (std.array_list.Managed(FilePair))! {
    let is_any_imported = view.files_are_named_out_of_sight || runs_code_out_of_sight;
    let is_any_required = is_any_imported || view.hands_on_any_module;
    let is_imported = std.array_list.Managed(bool).init(allocator);
    defer is_imported.deinit();
    is_imported.appendNTimes(false, interops.len)?;
    let is_required = std.array_list.Managed(bool).init(allocator);
    defer is_required.deinit();
    is_required.appendNTimes(false, interops.len)?;
    for (importer of compiled_files) {
        const scan = view.scan_of_fn(view.ctx, importer);
        for (l of scan.left_to_loader) { is_imported.items[l.file as usize] = true; }
        const sites = view.import_sites_fn(view.ctx, importer);
        const n = if (sites.len < scan.sites.len) sites.len else scan.sites.len;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const k = sites[i].kind;
            const is_imp = k == .Import || k == .ExportFrom || k == .ExportStar || k == .ImportCall || k == .ImportByTestRunner;
            const is_req = k == .ImportEquals || k == .Require || k == .ImportMetaRequire || k == .RequireByTestRunner;
            if (!is_imp && !is_req) continue;
            switch (scan.sites[i]) {
                .Module mod => {
                    switch (mod) {
                        .File f => { if (is_imp) is_imported.items[f as usize] = true else is_required.items[f as usize] = true; },
                        .Inner, .Facade, .Check, .Runtime, .External => {},
                    }
                },
                .Candidates range => {
                    let s: usize = range.start as usize;
                    const end: usize = range.end as usize;
                    while (s < end && s < scan.spellings.len) : (s += 1) {
                        switch (scan.spellings[s]) {
                            .File f => { if (is_imp) is_imported.items[f as usize] = true else is_required.items[f as usize] = true; },
                            .Inner, .Facade, .Check, .Runtime, .External => {},
                        }
                    }
                },
                .AllModules => { if (is_imp) is_any_imported = true else is_any_required = true; },
                .Unresolved, .Erased => {},
            }
        }
    }
    let is_required_as_text = std.array_list.Managed(bool).init(allocator);
    defer is_required_as_text.deinit();
    is_required_as_text.appendSlice(is_required.items)?;
    for (fp of forms) {
        if (is_required.items[fp.second as usize] && standsForString(view, fp.first) && standsForString(view, fp.second)) {
            is_required_as_text.items[fp.first as usize] = true;
        }
    }
    for (file of compiled_files) {
        const named_both = (is_any_imported || is_imported.items[file as usize]) && (is_any_required || is_required_as_text.items[file as usize]);
        const is_text = standsForString(view, file);
        const pl_opt = view.parsed_loader_fn(view.ctx, file);
        const is_val = is_text || (pl_opt != null && (pl_opt.?.parsesAsData() || pl_opt.?.isCss() || (view.runs_in_place && pl_opt.? == .Wasm)));
        if (named_both && is_val) {
            if (*it := interops[file as usize]) {
                if (it.kind == .Data && it.require_result == .DefaultExport) {
                    it.require_result = if (is_text && is_imported.items[file as usize]) .Namespace else .NamespaceIfImported;
                }
            }
        }
    }
    let checked_first = std.array_list.Managed(FilePair).init(allocator);
    errdefer checked_first.deinit();
    let code_checked_first = std.array_list.Managed(FilePair).init(allocator);
    defer code_checked_first.deinit();
    let keeps_entries: bool? = null;
    for (fp of forms) {
        const file = fp.first;
        const form = fp.second;
        const interop_opt = interops[file as usize];
        if (interop_opt == null) continue;
        const it = interop_opt.?;
        if (it.kind != .Data) {
            if (is_any_required || is_required.items[form as usize]) {
                code_checked_first.append(FilePair{ first: form, second: file })?;
            }
            const imp_after_req = (is_any_required || is_required.items[form as usize]) && (is_any_imported || is_imported.items[file as usize]);
            if (is_any_required || is_required.items[file as usize] || imp_after_req) {
                if (keeps_entries == null) { keeps_entries = !runs_code_out_of_sight && keepsEntriesOfModuleCache(view, compiled_files); }
                if (keeps_entries.?) {
                    checked_first.append(FilePair{ first: file, second: form })?;
                }
            }
            continue;
        }
        const read_by_req = it.require_result != .Namespace || standsForString(view, file);
        if (!read_by_req || !(is_any_required || is_required.items[file as usize])) continue;
        const is_first_form = checked_first.items.len == 0 || checked_first.items[checked_first.items.len - 1].first != file;
        if (is_first_form && it.require_result == .NamespaceIfImported) {
            checked_first.append(FilePair{ first: file, second: file })?;
        }
        checked_first.append(FilePair{ first: file, second: form })?;
    }
    let in_place_paths = findPathsThatAnswerInPlaceOfCode(allocator, view, compiled_files, interops)?;
    defer in_place_paths.deinit();
    checked_first.appendSlice(in_place_paths.items)?;
    for (fp of checked_first.items) {
        if (*it := interops[fp.second as usize]) { it.require_result = .NamespaceIfImported; }
        if (standsForString(view, fp.second) && !standsForString(view, fp.first)) {
            if (*it := interops[fp.first as usize]) {
                if (it.kind == .Data && it.require_result == .DefaultExport) { it.require_result = .NamespaceIfImported; }
            }
        }
    }
    checked_first.appendSlice(code_checked_first.items)?;
    let mod_forms = findModuleForms(allocator, view, compiled_files, interops)?;
    defer mod_forms.deinit();
    checked_first.appendSlice(mod_forms.items)?;
    sortCheckedFirst(checked_first.items, view);
    return move checked_first;
}

pub fn collectModules(allocator: std.mem.Allocator, view: *const ModuleSetInputView): ModuleSet! {
    let compiled_files = std.array_list.Managed(FileId).init(allocator);
    errdefer compiled_files.deinit();
    compiled_files.appendSlice(view.compiled_files)?;
    const empty_ctx: void = undefined;
    std.sort.pdq(FileId, compiled_files.items, empty_ctx, lessThanFileId);
    let interops = std.array_list.Managed(Interop?).init(allocator);
    errdefer interops.deinit();
    interops.appendNTimes(null, view.file_count)?;
    for (file of compiled_files.items) { interops.items[file as usize] = view.scan_of_fn(view.ctx, file).interop; }
    let req_from_loader = if (view.runs_in_place) {
        let copy = std.array_list.Managed(FileId).init(allocator);
        errdefer copy.deinit();
        copy.appendSlice(compiled_files.items)?;
        move copy
    } else {
        findFilesRequiredFromLoader(allocator, view, compiled_files.items)?
    };
    defer req_from_loader.deinit();
    for (file of req_from_loader.items) {
        if (standsForString(view, file)) {
            if (*it := interops.items[file as usize]) { if (it.kind == .Data) it.require_result = .Namespace; }
        }
    }
    for (file of compiled_files.items) {
        if (holdsDatabase(view, file)) {
            if (*it := interops.items[file as usize]) { if (it.kind == .Data) it.require_result = .Namespace; }
        }
    }
    let has_uncompiled = false;
    for (file of compiled_files.items) {
        for (ext of view.scan_of_fn(view.ctx, file).externals) {
            if (ext.kind == .UncompiledCode) {
                has_uncompiled = true;
                break;
            }
        }
        if (has_uncompiled) break;
    }
    const runs_out_of_sight = !view.runs_tests && (view.external_packages.len > 0 || has_uncompiled);
    let forms = findForms(allocator, view, compiled_files.items, interops.items)?;
    errdefer forms.deinit();
    let sibling_forms = findSiblingForms(allocator, view, compiled_files.items, interops.items)?;
    errdefer sibling_forms.deinit();
    let forms_require_checks_first = answerRequireWithWhatLoaderHolds(allocator, view, compiled_files.items, forms.items, interops.items, runs_out_of_sight)?;
    errdefer forms_require_checks_first.deinit();
    for (file of compiled_files.items) {
        if (*it := interops.items[file as usize]) {
            if (it.kind == .Data && it.require_result != .Namespace) { it.loader_returns_namespace = standsForString(view, file); }
        }
    }
    let other_modules = std.array_list.Managed(ModuleRef).init(allocator);
    errdefer other_modules.deinit();
    let external_kinds = std.array_list.Managed(ExternalKindEntry).init(allocator);
    errdefer external_kinds.deinit();
    let left_to_loader = std.array_list.Managed(LeftToLoaderEntry).init(allocator);
    errdefer left_to_loader.deinit();
    for (importer of compiled_files.items) {
        const scan = view.scan_of_fn(view.ctx, importer);
        let si: usize = 0;
        while (si < scan.sites.len) : (si += 1) {
            switch (scan.sites[si]) {
                .Module mod => {
                    switch (mod) {
                        .External ext => {
                            if (ans_file := view.code_answer_file_fn(view.ctx, importer, si)) {
                                left_to_loader.append(LeftToLoaderEntry{
                                    importer: ext.importer,
                                    specifier: ext.specifier,
                                    type_attribute: ext.type_attribute,
                                    target: ans_file,
                                })?;
                            }
                            other_modules.append(mod)?;
                        },
                        .File f => ensureRecord(view, interops.items, f),
                        .Runtime => other_modules.append(mod)?,
                        .Inner, .Facade, .Check => {},
                    }
                },
                .Candidates, .AllModules, .Unresolved, .Erased => {},
            }
        }
        for (cand of scan.candidates) {
            switch (cand) {
                .File f => ensureRecord(view, interops.items, f),
                .Runtime, .External => other_modules.append(cand)?,
                .Inner, .Facade, .Check => {},
            }
        }
        for (ext of scan.externals) {
            external_kinds.append(ExternalKindEntry{ importer: importer, specifier: ext.specifier, kind: ext.kind })?;
        }
    }
    for (ep of view.entry_points) { ensureRecord(view, interops.items, ep.file); }
    if (view.entry_points.len > 0) {
        const importer = view.entry_points[0].file;
        for (pkg of view.external_packages) {
            const spec = view.intern_atom_fn(view.ctx, pkg);
            other_modules.append(ModuleRef{ External: ExternalRef{ importer: importer, specifier: spec, type_attribute: null } })?;
            external_kinds.append(ExternalKindEntry{ importer: importer, specifier: spec, kind: .UncompiledCode })?;
        }
    }
    if (other_modules.items.len >= 2) {
        let i: usize = 1;
        while (i < other_modules.items.len) : (i += 1) {
            const key = other_modules.items[i];
            let j = i;
            while (j > 0 && view.compare_modules_fn(view.ctx, key, other_modules.items[j - 1]) == .lt) : (j -= 1) {
                other_modules.items[j] = other_modules.items[j - 1];
            }
            other_modules.items[j] = key;
        }
    }
    let om_write: usize = 0;
    for (m of other_modules.items) {
        if (om_write == 0 || !other_modules.items[om_write - 1].eql(m)) {
            other_modules.items[om_write] = m;
            om_write += 1;
        }
    }
    other_modules.items.len = om_write;
    mergeExternalKinds(&external_kinds);
    std.sort.pdq(LeftToLoaderEntry, left_to_loader.items, empty_ctx, lessThanLeftToLoader);
    let ll_write: usize = 0;
    for (e of left_to_loader.items) {
        if (ll_write == 0 || compareLeftKey(left_to_loader.items[ll_write - 1], e) != .eq || left_to_loader.items[ll_write - 1].target != e.target) {
            left_to_loader.items[ll_write] = e;
            ll_write += 1;
        }
    }
    left_to_loader.items.len = ll_write;
    let record_files = std.array_list.Managed(FileId).init(allocator);
    errdefer record_files.deinit();
    let fi: u32 = 0;
    while ((fi as usize) < interops.items.len) : (fi += 1) {
        if (interops.items[fi as usize] != null) { record_files.append(fi)?; }
    }
    let may_be_reevaluated = std.array_list.Managed(bool).init(allocator);
    errdefer may_be_reevaluated.deinit();
    may_be_reevaluated.appendNTimes(false, interops.items.len)?;
    return ModuleSet{
        allocator: allocator,
        compiled_files: move compiled_files,
        record_files: move record_files,
        other_modules: move other_modules,
        external_kinds: move external_kinds,
        runs_code_out_of_sight: runs_out_of_sight,
        left_to_loader: move left_to_loader,
        inner_modules: std.array_list.Managed(InnerRef).init(allocator),
        may_be_reevaluated: move may_be_reevaluated,
        reloadable_commonjs_files: std.array_list.Managed(FileId).init(allocator),
        interops: move interops,
        forms: move forms,
        forms_require_checks_first: move forms_require_checks_first,
        folders_of_databases: std.array_list.Managed(FileId).init(allocator),
        sibling_forms: move sibling_forms,
    };
}
