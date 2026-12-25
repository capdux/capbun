// Source: bun-v1.5.0 src/aot/compile/module_list.rs | Eco: decouple

pub const FileId = u32;
pub const Atom = u32;

pub enum ProjectId { Application, Runtime }
pub enum SourceKind { Program, Data, TypesOnly, Runtime }
pub enum ModuleKind { SourceText, CommonJs, Data, Other }
pub enum ModuleFormat { Esm, Cjs, Json, Css }
pub enum ModuleRequestKind { Import, Require }
pub enum EntryPointKind { Main, Additional, LoadedByTestRunner, Guessed }

pub enum Loader { Js, Jsx, Ts, Tsx, Json, Css, LocalCss, GlobalCss, File, Napi, SqliteEmbedded, Wasm, Html, Other }
pub enum ImportKind { Stmt, Require, Dynamic, RequireResolve, HtmlManifest }
pub enum ImportSiteKind {
    JsxRuntime, JsxPackage, Import, ExportFrom, ExportStar, ImportEquals, Require,
    ImportMetaRequire, RequireByTestRunner, ImportCall, ImportByTestRunner,
    RequireResolve, ImportMetaResolve, GetBuiltinModule, MockModule,
}
pub union(enum) ModuleRef { File: FileId, Inner: FileId, Facade: FileId, Check: FileId, Runtime: u16, External: []const u8 }

pub struct ModuleImport {
    is_external: bool,
    input_index: u32,
    input_loader: Loader,
    external_path: std.array_list.Managed(u8),
    kind: ImportKind,
    original: std.array_list.Managed(u8),

    ~init() {
        _.external_path.deinit();
        _.original.deinit();
    }
}

pub struct ModuleInput {
    path: std.array_list.Managed(u8),
    byte_count: u64,
    format: ModuleFormat?,
    imports: std.array_list.Managed(ModuleImport),
    code_byte_count: u64,

    ~init() {
        _.path.deinit();
        for (*imp of _.imports.items) imp.~init();
        _.imports.deinit();
    }
}

pub struct ModuleList {
    inputs: std.array_list.Managed(ModuleInput),
    entry_point: u32?,
    exports: std.array_list.Managed(std.array_list.Managed(u8)),
    inlined_strings: std.array_list.Managed(std.array_list.Managed(u8)),

    ~init() {
        for (*inp of _.inputs.items) inp.~init();
        _.inputs.deinit();
        for (*exp of _.exports.items) exp.deinit();
        _.exports.deinit();
        for (*s of _.inlined_strings.items) s.deinit();
        _.inlined_strings.deinit();
    }

    fn add_file(*_, allocator: std.mem.Allocator, display_path: []const u8, byte_count: u64)! {
        let p = std.array_list.Managed(u8).init(allocator);
        errdefer p.deinit();
        p.appendSlice(display_path)?;
        _.inputs.append(ModuleInput{
            path: move p,
            byte_count: byte_count,
            format: null,
            imports: std.array_list.Managed(ModuleImport).init(allocator),
            code_byte_count: 0,
        })?;
    }
}

pub struct ModuleBytesRecord {
    module: u32,
    functions: u32,
    code_bytes: u64,
    table_bytes: u64,
}

pub struct TextRange {
    offset: u32,
    length: u32,
}

pub struct EngineResultView {
    bytes_by_module: []const ModuleBytesRecord,
    inlined_ranges: []const TextRange,
    text: []const u8,
}

pub struct ListedModules {
    list: ModuleList,
    input_of_module: std.array_list.Managed(u32?),

    ~init() {
        _.list.~init();
        _.input_of_module.deinit();
    }

    fn finish(move _, allocator: std.mem.Allocator, engine_opt: (*const EngineResultView)?): ModuleList! {
        let result_list = move _.list;
        defer _.input_of_module.deinit();
        const engine = engine_opt ?? return result_list;
        for (rec of engine.bytes_by_module) {
            if (rec.module < _.input_of_module.items.len) {
                if (inp_idx := _.input_of_module.items[rec.module]) {
                    result_list.inputs.items[inp_idx].code_byte_count += rec.code_bytes;
                }
            }
        }
        for (rng of engine.inlined_ranges) {
            let copied = std.array_list.Managed(u8).init(allocator);
            errdefer copied.deinit();
            const start: usize = rng.offset;
            const end: usize = start + rng.length;
            if (end <= engine.text.len) copied.appendSlice(engine.text[start..end])?;
            result_list.inlined_strings.append(move copied)?;
        }
        return result_list;
    }
}

pub struct UnreachedFile {
    path: []const u8,
    display_path: []const u8,
    byte_count: usize,
    kind: SourceKind,
    loader: Loader,
    loads: []const []const u8,
    asked_for_by: []const []const u8,
}

pub struct SpelledModule {
    module: ModuleRef,
    spelling: []const u8,
}

pub union(enum) SiteAnswer {
    Module: ModuleRef,
    ComputedModules: []const SpelledModule,
    Failed,
    Other,
}

pub struct ImportSiteEntry {
    kind: ImportSiteKind,
    constant_specifier: ([]const u8)?,
    answer: SiteAnswer?,
}

pub struct PassedRequest {
    kind: ModuleRequestKind,
    target: ModuleRef,
}

pub struct FileDescriptor {
    file: FileId,
    file_name: []const u8,
    display_path: []const u8,
    plugin_namespace: ([]const u8)?,
    plugin_path: ([]const u8)?,
    byte_count: u64,
    kind: SourceKind,
    loader: Loader,
    module_kind: ModuleKind?,
    is_compiled: bool,
    is_lib: bool,
    is_database_folder: bool,
    text: []const u8,
    loaded_files: []const FileId,
    export_names: []const []const u8,
    import_sites: []const ImportSiteEntry,
    requests: []const PassedRequest,
}

pub struct ProgramModuleEntry {
    project: ProjectId?,
    file: FileId?,
}

pub struct ValueSourceEdge {
    user: []const u8,
    source: []const u8,
}

pub struct FileReadEntry {
    module_path: []const u8,
    read_path: []const u8,
    size: u64,
}

pub union(enum) ModuleNotInProgram {
    LeftOut: FileId,
    Unreached: usize,
}

pub fn is_embedded_when_loaded(loader: Loader): bool {
    return loader == .File || loader == .Napi || loader == .SqliteEmbedded || loader == .Wasm;
}

pub fn import_kind(site: ImportSiteKind): ImportKind? {
    return switch (site) {
        .JsxRuntime, .JsxPackage, .Import, .ExportFrom, .ExportStar => .Stmt,
        .ImportEquals, .Require, .ImportMetaRequire, .RequireByTestRunner => .Require,
        .ImportCall, .ImportByTestRunner => .Dynamic,
        .RequireResolve, .ImportMetaResolve => .RequireResolve,
        .GetBuiltinModule, .MockModule => null,
    };
}

fn is_word_byte(byte: u8): bool {
    return (byte >= 'a' && byte <= 'z')
        || (byte >= 'A' && byte <= 'Z')
        || (byte >= '0' && byte <= '9')
        || byte == '_' || byte == '$' || byte >= 0x80;
}

pub fn find_names(
    allocator: std.mem.Allocator,
    names: *const std.StringHashMap(void),
    text: []const u8,
): (std.array_list.Managed([]const u8))! {
    let found = std.array_list.Managed([]const u8).init(allocator);
    errdefer found.deinit();
    let pos: usize = 0;
    while (pos < text.len) {
        while (pos < text.len && !is_word_byte(text[pos])) : (pos += 1) {}
        const start = pos;
        while (pos < text.len && is_word_byte(text[pos])) : (pos += 1) {}
        if (pos > start) {
            const word = text[start..pos];
            if (k := names.getKey(word)) {
                found.append(k)?;
            }
        }
    }
    let it = names.keyIterator();
    while (key_ptr := it.next()) {
        const name = key_ptr.*;
        let all_word = true;
        for (b of name) {
            if (!is_word_byte(b)) { all_word = false; break; }
        }
        if (!all_word && std.mem.indexOf(u8, text, name) != null) {
            found.append(name)?;
        }
    }
    return found;
}

pub fn add_value_sources(
    allocator: std.mem.Allocator,
    edges: []const ValueSourceEdge,
    listed: *std.StringHashMap(void),
): (std.StringHashMap(void))! {
    let users = std.array_list.Managed([]const u8).init(allocator);
    defer users.deinit();
    let kit = listed.keyIterator();
    while (kp := kit.next()) users.append(kp.*)?;

    let added = std.StringHashMap(void).init(allocator);
    errdefer added.deinit();
    while (users.items.len > 0) {
        const user = users.pop().?;
        for (edge of edges) {
            if (!std.mem.eql(u8, edge.user, user)) continue;
            const gop = listed.getOrPut(edge.source)?;
            if (!gop.found_existing) {
                added.put(edge.source, {})?;
                users.append(edge.source)?;
            }
        }
    }
    return added;
}

struct CandidateNotInProgram {
    module: ModuleNotInProgram,
    path: []const u8,
    loads: std.array_list.Managed([]const u8),

    ~init() {
        _.loads.deinit();
    }
}

pub fn find_modules_that_chose_others(
    allocator: std.mem.Allocator,
    files: []const FileDescriptor,
    files_read_modules: *const std.StringHashMap(void),
    files_of_program: []const FileId,
    bundled_pages: *const std.AutoHashMap(FileId, void),
    unreached: []const UnreachedFile,
): (std.array_list.Managed(ModuleNotInProgram))! {
    let is_of_program = std.AutoHashMap(FileId, void).init(allocator);
    defer is_of_program.deinit();
    let loaded_by_program = std.AutoHashMap(FileId, void).init(allocator);
    defer loaded_by_program.deinit();
    for (f of files_of_program) {
        is_of_program.put(f, {})?;
        for (lf of files[f].loaded_files) loaded_by_program.put(lf, {})?;
    }

    let chosen = std.StringHashMap(void).init(allocator);
    defer chosen.deinit();
    for (desc of files) {
        if (!desc.is_compiled) continue;
        if (desc.kind == .Data
            && !loaded_by_program.contains(desc.file)
            && (is_of_program.contains(desc.file)
                || bundled_pages.contains(desc.file)
                || is_embedded_when_loaded(desc.loader)))
        {
            chosen.put(desc.file_name, {})?;
        }
    }
    for (u of unreached) {
        if (u.kind == .Data && is_embedded_when_loaded(u.loader)) {
            chosen.put(u.path, {})?;
        }
    }

    let rest = std.array_list.Managed(CandidateNotInProgram).init(allocator);
    defer {
        for (*c of rest.items) c.~init();
        rest.deinit();
    }
    for (desc of files) {
        if (!desc.is_compiled || desc.kind != .Program || is_of_program.contains(desc.file)) continue;
        let loads = std.array_list.Managed([]const u8).init(allocator);
        errdefer loads.deinit();
        for (lf of desc.loaded_files) loads.append(files[lf].file_name)?;
        for (u of unreached) {
            for (asker of u.asked_for_by) {
                if (std.mem.eql(u8, asker, desc.file_name)) loads.append(u.path)?;
            }
        }
        rest.append(CandidateNotInProgram{
            module: ModuleNotInProgram{ LeftOut: desc.file },
            path: desc.file_name,
            loads: move loads,
        })?;
    }
    let ui: usize = 0;
    while (ui < unreached.len) : (ui += 1) {
        const u = unreached[ui];
        if (u.kind != .Program) continue;
        let loads = std.array_list.Managed([]const u8).init(allocator);
        errdefer loads.deinit();
        loads.appendSlice(u.loads)?;
        for (u2 of unreached) {
            for (asker of u2.asked_for_by) {
                if (std.mem.eql(u8, asker, u.path)) loads.append(u2.path)?;
            }
        }
        rest.append(CandidateNotInProgram{
            module: ModuleNotInProgram{ Unreached: ui },
            path: u.path,
            loads: move loads,
        })?;
    }

    let found = std.array_list.Managed(ModuleNotInProgram).init(allocator);
    errdefer found.deinit();
    while (true) {
        let added_any = false;
        let write_i: usize = 0;
        let read_i: usize = 0;
        while (read_i < rest.items.len) : (read_i += 1) {
            let matches = files_read_modules.contains(rest.items[read_i].path);
            if (!matches) {
                for (ld of rest.items[read_i].loads.items) {
                    if (chosen.contains(ld)) { matches = true; break; }
                }
            }
            if (matches) {
                chosen.put(rest.items[read_i].path, {})?;
                found.append(rest.items[read_i].module)?;
                rest.items[read_i].~init();
                added_any = true;
            } else {
                if (write_i != read_i) rest.items[write_i] = rest.items[read_i];
                write_i += 1;
            }
        }
        rest.items.len = write_i;
        if (!added_any) return found;
    }
}

pub struct ExpectedNameFile {
    file: FileId,
    byte_count: u64,
}

pub fn find_files_of_expected_names(
    allocator: std.mem.Allocator,
    expected_names: []const []const u8,
    runtime_texts: []const []const u8,
    files: []const FileDescriptor,
    files_of_program: []const FileId,
): (std.array_list.Managed(ExpectedNameFile))! {
    let remaining = std.StringHashMap(void).init(allocator);
    defer remaining.deinit();
    for (n of expected_names) remaining.put(n, {})?;

    for (txt of runtime_texts) {
        if (remaining.count() == 0) return std.array_list.Managed(ExpectedNameFile).init(allocator);
        let hits = find_names(allocator, &remaining, txt)?;
        defer hits.deinit();
        for (h of hits.items) { * = remaining.remove(h); }
    }
    let in_program = std.AutoHashMap(FileId, void).init(allocator);
    defer in_program.deinit();
    for (f of files_of_program) {
        in_program.put(f, {})?;
        if (remaining.count() == 0) return std.array_list.Managed(ExpectedNameFile).init(allocator);
        let hits = find_names(allocator, &remaining, files[f].text)?;
        defer hits.deinit();
        for (h of hits.items) { * = remaining.remove(h); }
    }

    let unexplained = std.StringHashMap(void).init(allocator);
    defer unexplained.deinit();
    let rit = remaining.keyIterator();
    while (kp := rit.next()) unexplained.put(kp.*, {})?;

    let candidates = std.array_list.Managed(ExpectedNameFile).init(allocator);
    defer candidates.deinit();
    let has_names_flags = std.array_list.Managed(bool).init(allocator);
    defer has_names_flags.deinit();
    for (desc of files) {
        if (in_program.contains(desc.file)) continue;
        let hits = find_names(allocator, &remaining, desc.text)?;
        defer hits.deinit();
        for (h of hits.items) { * = unexplained.remove(h); }
        if (!desc.is_lib && !std.mem.startsWith(u8, desc.file_name, "/$bun/")) {
            candidates.append(ExpectedNameFile{ file: desc.file, byte_count: desc.text.len })?;
            has_names_flags.append(hits.items.len > 0)?;
        }
    }
    const is_any = unexplained.count() > 0;
    let out = std.array_list.Managed(ExpectedNameFile).init(allocator);
    errdefer out.deinit();
    let ci: usize = 0;
    while (ci < candidates.items.len) : (ci += 1) {
        if (has_names_flags.items[ci] || is_any) out.append(candidates.items[ci])?;
    }
    return out;
}

pub struct Collector {
    allocator: std.mem.Allocator,
    files: []const FileDescriptor,
    input_of_file: []const u32?,

    fn describe(file: FileId): ModuleInput! {
        const desc = _.files[file];
        let imports = std.array_list.Managed(ModuleImport).init(_.allocator);
        errdefer {
            for (*imp of imports.items) imp.~init();
            imports.deinit();
        }
        for (site of desc.import_sites) {
            _.add_imports(site, &imports)?;
        }
        _.add_requests_passed_on(desc, &imports)?;
        return ModuleInput{
            path: _.build_path(desc)?,
            byte_count: desc.byte_count,
            format: _.format_of(desc),
            imports: move imports,
            code_byte_count: 0,
        };
    }

    fn build_path(desc: FileDescriptor): (std.array_list.Managed(u8))! {
        let out = std.array_list.Managed(u8).init(_.allocator);
        errdefer out.deinit();
        if (ns := desc.plugin_namespace) {
            if (pp := desc.plugin_path) {
                out.appendSlice(ns)?;
                out.append(':')?;
                out.appendSlice(pp)?;
                return out;
            }
        }
        out.appendSlice(desc.display_path)?;
        return out;
    }

    fn format_of(desc: FileDescriptor): ModuleFormat? {
        return switch (desc.loader) {
            .Js, .Jsx, .Ts, .Tsx => {
                const mk = desc.module_kind ?? return null;
                return switch (mk) {
                    .SourceText => .Esm,
                    .CommonJs => .Cjs,
                    else => null,
                };
            },
            .Json => .Json,
            .Css, .LocalCss, .GlobalCss => .Css,
            else => null,
        };
    }

    fn export_names(file: FileId): (std.array_list.Managed(std.array_list.Managed(u8)))! {
        let names = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
        errdefer {
            for (*n of names.items) n.deinit();
            names.deinit();
        }
        for (name of _.files[file].export_names) {
            let copied = std.array_list.Managed(u8).init(_.allocator);
            errdefer copied.deinit();
            copied.appendSlice(name)?;
            names.append(move copied)?;
        }
        return names;
    }

    fn add_imports(site: ImportSiteEntry, imports: *std.array_list.Managed(ModuleImport))! {
        const kind = import_kind(site.kind) ?? return;
        const answer = site.answer ?? return;
        switch (answer) {
            .Module => |module| {
                if (written := site.constant_specifier) {
                    if (imp := _.import_of(kind, module, written)?) imports.append(move imp)?;
                }
            },
            .ComputedModules => |spelled| {
                for (it of spelled) {
                    if (imp := _.import_of(kind, it.module, it.spelling)?) imports.append(move imp)?;
                }
            },
            .Failed => {
                if (written := site.constant_specifier) {
                    imports.append(_.make_external_import(kind, written, written)?)?;
                }
            },
            .Other => {},
        }
    }

    fn add_requests_passed_on(desc: FileDescriptor, imports: *std.array_list.Managed(ModuleImport))! {
        for (req of desc.requests) {
            const kind: ImportKind = if (req.kind == .Import) .Stmt else .Require;
            let imp_opt = _.import_of_file(kind, req.target, "")?;
            if (imp := imp_opt) {
                let dup = false;
                for (listed of imports.items) {
                    if (!listed.is_external && listed.input_index == imp.input_index && listed.input_loader == imp.input_loader) {
                        dup = true;
                        break;
                    }
                }
                if (!dup) {
                    imports.append(move imp)?;
                } else {
                    imp.~init();
                }
            }
        }
    }

    fn builtin_path(specifier: []const u8): []const u8 {
        if (std.mem.startsWith(u8, specifier, "node:")) return specifier[5..];
        return specifier;
    }

    fn make_external_import(kind: ImportKind, path: []const u8, original: []const u8): ModuleImport! {
        let p = std.array_list.Managed(u8).init(_.allocator);
        errdefer p.deinit();
        p.appendSlice(path)?;
        let orig = std.array_list.Managed(u8).init(_.allocator);
        errdefer orig.deinit();
        orig.appendSlice(original)?;
        return ModuleImport{
            is_external: true,
            input_index: 0,
            input_loader: .Other,
            external_path: move p,
            kind: kind,
            original: move orig,
        };
    }

    fn import_of(kind: ImportKind, module: ModuleRef, original: []const u8): (ModuleImport?)! {
        return switch (module) {
            .Runtime => _.make_external_import(kind, _.builtin_path(original), original)?,
            .External => |spec| _.make_external_import(kind, spec, original)?,
            else => _.import_of_file(kind, module, original)?,
        };
    }

    fn import_of_file(kind: ImportKind, module: ModuleRef, original: []const u8): (ModuleImport?)! {
        const target: FileId = switch (module) {
            .File, .Inner, .Facade, .Check => |t| t,
            .Runtime, .External => return null,
        };
        const input_idx = _.input_of_file[target] ?? return null;
        const loader = _.files[target].loader;
        let orig = std.array_list.Managed(u8).init(_.allocator);
        errdefer orig.deinit();
        orig.appendSlice(original)?;
        return ModuleImport{
            is_external: false,
            input_index: input_idx,
            input_loader: loader,
            external_path: std.array_list.Managed(u8).init(_.allocator),
            kind: if (loader == .Html) .HtmlManifest else kind,
            original: move orig,
        };
    }
}

pub fn collect_module_list(
    allocator: std.mem.Allocator,
    files: []const FileDescriptor,
    modules: []const ProgramModuleEntry,
    main_entry: FileId?,
    unreached: []const UnreachedFile,
    files_read: []const FileReadEntry,
    value_sources: []const ValueSourceEdge,
    bundled_pages: *const std.AutoHashMap(FileId, void),
    expected_names: []const []const u8,
    runtime_texts: []const []const u8,
): ListedModules! {
    let input_of_file = std.array_list.Managed(u32?).init(allocator);
    defer input_of_file.deinit();
    input_of_file.appendNTimes(null, files.len)?;

    let listed_files = std.array_list.Managed(FileId).init(allocator);
    defer listed_files.deinit();
    let input_of_module = std.array_list.Managed(u32?).init(allocator);
    errdefer input_of_module.deinit();

    for (mod of modules) {
        let mapped: u32? = null;
        if (proj := mod.project) {
            if (proj == .Application) {
                if (fid := mod.file) {
                    const desc = files[fid];
                    if ((desc.kind == .Program || desc.kind == .Data) && !desc.is_database_folder) {
                        if (input_of_file.items[fid] == null) {
                            input_of_file.items[fid] = @intCast(listed_files.items.len);
                            listed_files.append(fid)?;
                        }
                        mapped = input_of_file.items[fid];
                    }
                }
            }
        }
        input_of_module.append(mapped)?;
    }

    let files_of_program = std.array_list.Managed(FileId).init(allocator);
    defer files_of_program.deinit();
    files_of_program.appendSlice(listed_files.items)?;

    let files_read_modules = std.StringHashMap(void).init(allocator);
    defer files_read_modules.deinit();
    for (fr of files_read) files_read_modules.put(fr.module_path, {})?;

    let found = find_modules_that_chose_others(
        allocator,
        files,
        &files_read_modules,
        files_of_program.items,
        bundled_pages,
        unreached,
    )?;
    defer found.deinit();

    let listed_paths = std.StringHashMap(void).init(allocator);
    defer listed_paths.deinit();
    for (f of files_of_program.items) listed_paths.put(files[f].file_name, {})?;
    for (item of found.items) {
        switch (item) {
            .LeftOut => |f| listed_paths.put(files[f].file_name, {})?,
            .Unreached => |u| listed_paths.put(unreached[u].path, {})?,
        }
    }
    let added = add_value_sources(allocator, value_sources, &listed_paths)?;
    defer added.deinit();
    for (desc of files) {
        if (desc.is_compiled && added.remove(desc.file_name)) {
            found.append(ModuleNotInProgram{ LeftOut: desc.file })?;
        }
    }
    let ui: usize = 0;
    while (ui < unreached.len) : (ui += 1) {
        if (added.remove(unreached[ui].path)) {
            found.append(ModuleNotInProgram{ Unreached: ui })?;
        }
    }

    let unreached_indices = std.array_list.Managed(usize).init(allocator);
    defer unreached_indices.deinit();
    for (item of found.items) {
        switch (item) {
            .LeftOut => |f| {
                input_of_file.items[f] = @intCast(listed_files.items.len);
                listed_files.append(f)?;
            },
            .Unreached => |u| unreached_indices.append(u)?,
        }
    }

    const collector = Collector{ allocator: allocator, files: files, input_of_file: input_of_file.items };
    let inputs = std.array_list.Managed(ModuleInput).init(allocator);
    errdefer {
        for (*inp of inputs.items) inp.~init();
        inputs.deinit();
    }
    for (f of listed_files.items) inputs.append(collector.describe(f)?)?;

    let of_types = find_files_of_expected_names(allocator, expected_names, runtime_texts, files, files_of_program.items)?;
    defer of_types.deinit();
    for (et of of_types.items) {
        if (input_of_file.items[et.file] != null) continue;
        inputs.append(ModuleInput{
            path: collector.build_path(files[et.file])?,
            byte_count: et.byte_count,
            format: null,
            imports: std.array_list.Managed(ModuleImport).init(allocator),
            code_byte_count: 0,
        })?;
    }

    let list = ModuleList{
        inputs: move inputs,
        entry_point: if (m := main_entry) input_of_file.items[m] else null,
        exports: if (m := main_entry) collector.export_names(m)? else std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
        inlined_strings: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
    };
    errdefer list.~init();
    for (u_idx of unreached_indices.items) {
        list.add_file(allocator, unreached[u_idx].display_path, unreached[u_idx].byte_count)?;
    }
    for (fr of files_read) {
        if (listed_paths.contains(fr.module_path)) {
            list.add_file(allocator, fr.read_path, fr.size)?;
        }
    }
    return ListedModules{ list: move list, input_of_module: move input_of_module };
}
