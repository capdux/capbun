// Source: bun-v1.5.0 src/aot/load/sources.rs | Eco: decouple

pub type FileId = u32;
pub type RuntimeModule = u16;
pub type RuntimeFunction = u16;
pub type Loader = u8;
pub type Atom = u32;
pub type ExprId = u32;
pub type CallId = u32;
pub type BuiltinId = u16;

pub const ATOM_EVAL: Atom = 1;
pub const ATOM_FUNCTION: Atom = 2;
pub const BUILTIN_REFLECT_SET: BuiltinId = 10;
pub const BUILTIN_OBJECT_ASSIGN: BuiltinId = 11;
pub const LOADER_JSON: Loader = 7;
pub const VIRTUAL_ROOT: []const u8 = "/$bun/";
pub const JSON_PARSE_ERROR_FOR_BLANK_TEXT: []const u8 = "JSON Parse error: Unexpected EOF";

pub enum LowerSourceKind { Program, RuntimeModule: RuntimeModule, RuntimeFunctions }

pub enum SourceKind {
    Program,
    Data,
    RuntimeModule: RuntimeModule,
    RuntimeFunctions,
    TypesOnly,

    fn lowering_kind(): LowerSourceKind? {
        switch (_) {
            .Program, .Data => return .Program,
            .RuntimeModule m => return LowerSourceKind{ RuntimeModule: m },
            .RuntimeFunctions => return .RuntimeFunctions,
            .TypesOnly => return null,
        }
    }

    fn is_data(): bool { return _ == .Data; }
    fn is_program(): bool { return _ == .Program; }
}

pub enum EntryPointKind: u8 { Main, Additional, LoadedByTestRunner, HostLoadedModule, ImportedModule, Library }
pub struct EntryPoint { file: FileId, kind: EntryPointKind }
pub struct ModulePaths { public_path: []const u8, display_path: []const u8 }
pub struct RuntimeModuleFile { module: RuntimeModule, file: FileId }
pub struct Location { start: u32 = 0, len: u32 = 0 }
pub struct RefusedAt { loader: Loader, loc: Location }
pub struct PluginModuleName { namespace: std.array_list.Managed(u8), path: std.array_list.Managed(u8) }
pub struct FileWithQuery { file: std.array_list.Managed(u8), query: std.array_list.Managed(u8) }
pub struct NamedModule { name: []const u8 }

pub struct ResolvedBuiltins {
    evaluator_comes_out_flag: bool = false,
    mentions_evaluator_flag: bool = false,
    may_call_unnamed_flag: bool = false,
    replaces_promise_flag: bool = false,
    global_obj_exprs: []const ExprId = [],
    expr_builtins: []const BuiltinId? = [],

    fn evaluator_comes_out(): bool { return _.evaluator_comes_out_flag; }
    fn mentions_evaluator(): bool { return _.mentions_evaluator_flag; }
    fn may_call_unnamed_evaluator(): bool { return _.may_call_unnamed_flag; }
    fn replaces_promise(): bool { return _.replaces_promise_flag; }
    fn is_global_object(expr: ExprId): bool {
        for (e of _.global_obj_exprs) { if (e == expr) return true; }
        return false;
    }
    fn builtin_of_expression(expr: ExprId): BuiltinId? {
        if (expr < _.expr_builtins.len) return _.expr_builtins[expr];
        return null;
    }
}

pub struct ParsedSource {
    kind: SourceKind,
    loader: Loader,
    plugin_module: PluginModuleName? = null,
    file_with_query: FileWithQuery? = null,
    web_assembly: std.array_list.Managed(u8)? = null,
    has_compiled_components: bool = false,
    depends_on_more_than_source: bool = false,
    parse_failure: std.array_list.Managed(u8)? = null,
    refused_at: RefusedAt? = null,
    is_language_assumed: bool = false,
    builtins: ResolvedBuiltins = ResolvedBuiltins{},
    library_modules_named_in_text_left_to_run_time: std.array_list.Managed(RuntimeModule),
    manual_mocks: std.array_list.Managed(std.array_list.Managed(u8)),
    named_modules_list: []const NamedModule = [],
    byte_count: usize = 0,

    static fn init(allocator: std.mem.Allocator, kind: SourceKind, loader: Loader): ParsedSource {
        return ParsedSource{
            kind: kind,
            loader: loader,
            library_modules_named_in_text_left_to_run_time: std.array_list.Managed(RuntimeModule).init(allocator),
            manual_mocks: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
        };
    }

    ~init() {
        if (pm := _.plugin_module) { let m = pm; m.namespace.deinit(); m.path.deinit(); }
        if (fq := _.file_with_query) { let m = fq; m.file.deinit(); m.query.deinit(); }
        if (wa := _.web_assembly) { let m = wa; m.deinit(); }
        if (pf := _.parse_failure) { let m = pf; m.deinit(); }
        _.library_modules_named_in_text_left_to_run_time.deinit();
        for (*mm of _.manual_mocks.items) mm.deinit();
        _.manual_mocks.deinit();
    }

    fn named_modules(): []const NamedModule { return _.named_modules_list; }
}

pub enum UnOp: u8 { Other, Delete }
pub enum PropKey { Name: Atom, Computed }
pub struct IdSpan { start: u32 = 0, len: u32 = 0 }
pub struct PropNode { key: PropKey }
pub struct CallNode { callee: ExprId, args: IdSpan }

pub enum ExprKind {
    Ident: Atom,
    String: Atom,
    Object: IdSpan,
    Call: CallId,
    Assign: ExprId,
    Unary: struct { op: UnOp, operand: ExprId },
    Dot: struct { obj: ExprId, name: Atom },
    Index: struct { obj: ExprId, index: ExprId },
    As: ExprId,
    Other,
}

pub struct ExprNode { kind: ExprKind }

pub struct HirFile {
    exprs: []const ExprNode,
    calls: []const CallNode,
    props: []const PropNode,
    ids: []const u32,
    replaced_evaluation_count: usize = 0,

    fn skip_type_assertions(expr: ExprId): ExprId {
        let cur = expr;
        while (true) {
            switch (_.exprs[cur].kind) {
                .As inner => cur = inner,
                else => return cur,
            }
        }
    }
}

pub enum ImportSiteKind: u8 { Other, LoadsModule }
pub struct ImportSite { kind: ImportSiteKind }
pub enum CodeAnswer { None, File: FileId, ComputedModules: []const FileId }

pub struct CompiledFile {
    import_sites: []const ImportSite,
    code_answers: []const CodeAnswer,
}

pub struct ModuleSlot {
    path_text: []const u8,
    hir: *const HirFile,
    compiled: CompiledFile?,
    payload: (*const ParsedSource)?,
}

pub struct FilesView {
    modules: []const ModuleSlot,
    compiled_files: []const FileId,

    fn parsed_source(file: FileId): (*const ParsedSource)? { return _.modules[file].payload; }
    fn hir(file: FileId): *const HirFile { return _.modules[file].hir; }
    fn compiled(file: FileId): CompiledFile? { return _.modules[file].compiled; }
    fn path_of(file: FileId): []const u8 { return _.modules[file].path_text; }
}

pub struct RuntimeFuncMeta { file: []const u8, export_name: []const u8, func: RuntimeFunction }

pub struct Manifest {
    functions: []const RuntimeFuncMeta = [],

    fn builtin_function_id(path: []const u8, export_name: []const u8): RuntimeFunction? {
        for (entry of _.functions) {
            if (std.mem.eql(u8, entry.file, path) && std.mem.eql(u8, entry.export_name, export_name)) {
                return entry.func;
            }
        }
        return null;
    }
}

pub fn is_name_of_evaluator(name: Atom): bool {
    return name == ATOM_EVAL || name == ATOM_FUNCTION;
}

pub fn may_evaluate_text(files: *const FilesView): bool {
    let any_comes_out = false;
    let any_mentions = false;
    let any_unnamed = false;
    for (file of files.compiled_files) {
        if (src := files.parsed_source(file)) {
            if (src.builtins.evaluator_comes_out()) any_comes_out = true;
            if (src.builtins.mentions_evaluator()) any_mentions = true;
            if (src.builtins.may_call_unnamed_evaluator()) any_unnamed = true;
        }
    }
    return any_comes_out || (any_mentions && any_unnamed);
}

fn is_key_of_evaluator(hir: *const HirFile, key: ExprId): bool {
    const k = hir.skip_type_assertions(key);
    switch (hir.exprs[k].kind) {
        .String name => return is_name_of_evaluator(name),
        else => return false,
    }
}

fn has_key_of_evaluator(hir: *const HirFile, object: ExprId): bool {
    const o = hir.skip_type_assertions(object);
    const props_span: IdSpan = switch (hir.exprs[o].kind) { .Object s => s, else => return false };
    let i: u32 = 0;
    while (i < props_span.len) : (i += 1) {
        switch (hir.props[props_span.start + i].key) {
            .Name name => { if (is_name_of_evaluator(name)) return true; },
            .Computed => {},
        }
    }
    return false;
}

pub fn writes_evaluator(hir: *const HirFile, source: *const ParsedSource): bool {
    for (expr of hir.exprs) {
        let target: ExprId = 0;
        let has_target = false;
        switch (expr.kind) {
            .Assign t => { target = t; has_target = true; },
            .Unary u => { if (u.op == .Delete) { target = u.operand; has_target = true; } },
            .Call cid => {
                const call = hir.calls[cid];
                if (call.args.len == 0) continue;
                const first_arg = hir.ids[call.args.start];
                if (!source.builtins.is_global_object(hir.skip_type_assertions(first_arg))) continue;
                const callee = hir.skip_type_assertions(call.callee);
                if (bid := source.builtins.builtin_of_expression(callee)) {
                    if (bid == BUILTIN_REFLECT_SET && call.args.len >= 2) {
                        if (is_key_of_evaluator(hir, hir.ids[call.args.start + 1])) return true;
                    } else if (bid == BUILTIN_OBJECT_ASSIGN) {
                        let ai: u32 = 1;
                        while (ai < call.args.len) : (ai += 1) {
                            if (has_key_of_evaluator(hir, hir.ids[call.args.start + ai])) return true;
                        }
                    }
                }
                continue;
            },
            else => continue,
        }
        if (!has_target) continue;
        switch (hir.exprs[hir.skip_type_assertions(target)].kind) {
            .Ident name => { if (is_name_of_evaluator(name)) return true; },
            .Dot d => { if (is_name_of_evaluator(d.name) && source.builtins.is_global_object(hir.skip_type_assertions(d.obj))) return true; },
            .Index ix => { if (is_key_of_evaluator(hir, ix.index) && source.builtins.is_global_object(hir.skip_type_assertions(ix.obj))) return true; },
            else => {},
        }
    }
    return false;
}

pub fn may_replace_evaluators(files: *const FilesView, can_load_code_at_run_time: bool): bool {
    let any_replaced = false;
    for (file of files.compiled_files) {
        if (files.hir(file).replaced_evaluation_count > 0) { any_replaced = true; break; }
    }
    if (!any_replaced) return false;
    if (can_load_code_at_run_time || may_evaluate_text(files)) return true;
    for (file of files.compiled_files) {
        if (src := files.parsed_source(file)) {
            if (writes_evaluator(files.hir(file), src)) return true;
        }
    }
    return false;
}

pub fn find_runtime_function(manifest: *const Manifest, compiler_fns: []const RuntimeFuncMeta, path: []const u8, export_name: []const u8): RuntimeFunction? {
    if (id := manifest.builtin_function_id(path, export_name)) return id;
    if (!std.mem.startsWith(u8, path, VIRTUAL_ROOT)) return null;
    const archive = path[VIRTUAL_ROOT.len..];
    if (!std.mem.endsWith(u8, archive, ".ts")) return null;
    const file = archive[0..archive.len - 3];
    for (data of compiler_fns) {
        if (std.mem.eql(u8, data.file, file) && std.mem.eql(u8, data.export_name, export_name)) return data.func;
    }
    return null;
}

fn is_absolute_path(path: []const u8): bool {
    return path.len > 0 && path[0] == '/';
}

fn path_basename(path: []const u8): []const u8 {
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') return path[i + 1..];
    }
    return path;
}

fn path_extension(path: []const u8): []const u8 {
    const base = path_basename(path);
    if (dot := std.mem.lastIndexOfScalar(u8, base, '.')) {
        if (dot > 0) return base[dot..];
    }
    return "";
}

fn is_code_loader(loader: Loader): bool {
    return loader >= 1 && loader <= 4;
}

fn is_name_of_text(path: []const u8): bool {
    return std.mem.indexOf(u8, path, "%3f") != null && std.mem.endsWith(u8, path, ".mjs");
}

pub struct SourceEntry {
    kind: SourceKind,
    loader: Loader,
    byte_count: u64,
    depends_on_more_than_source: bool,
    is_second_form: bool,
    public_path: std.array_list.Managed(u8),
    display_path: std.array_list.Managed(u8),
    diagnostic_path: std.array_list.Managed(u8),

    ~init() {
        _.public_path.deinit();
        _.display_path.deinit();
        _.diagnostic_path.deinit();
    }
}

pub type MayBeEmbeddedFn = *const fn (*const void, []const u8): bool;

pub struct Sources {
    allocator: std.mem.Allocator,
    entries: std.array_list.Managed(SourceEntry),
    project_root: std.array_list.Managed(u8),
    root_of_executable: std.array_list.Managed(u8)?,
    levels_above_root: usize,
    entry_points: std.array_list.Managed(EntryPoint),
    runtime_module_files: std.array_list.Managed(RuntimeModuleFile),
    modules_named_at_run_time: std.array_list.Managed(RuntimeModule),
    web_assembly_files: std.array_list.Managed(FileId),
    entry_points_found_by_computed_names: std.array_list.Managed(FileId),
    found_entry_point_count: usize,
    manifest: *const Manifest,
    compiler_fns: []const RuntimeFuncMeta,
    hides_source_paths: bool,
    files_left_on_disk: std.array_list.Managed(FileId),
    replaces_promise_cached: bool?,
    holds_source_paths_flag: bool,

    ~init() {
        for (*e of _.entries.items) e.~init();
        _.entries.deinit();
        _.project_root.deinit();
        if (r := _.root_of_executable) { let m = r; m.deinit(); }
        _.entry_points.deinit();
        _.runtime_module_files.deinit();
        _.modules_named_at_run_time.deinit();
        _.web_assembly_files.deinit();
        _.entry_points_found_by_computed_names.deinit();
        _.files_left_on_disk.deinit();
    }

    fn replaces_promise(*_, files: *const FilesView): bool {
        if (cached := _.replaces_promise_cached) return cached;
        let replaced = false;
        for (file of files.compiled_files) {
            if (src := files.parsed_source(file)) {
                if (src.builtins.replaces_promise()) { replaced = true; break; }
            }
        }
        _.replaces_promise_cached = replaced;
        return replaced;
    }

    fn kind(file: FileId): SourceKind { return _.entries.items[file].kind; }
    fn depends_on_more_than_source(file: FileId): bool { return _.entries.items[file].depends_on_more_than_source; }
    fn is_second_form(file: FileId): bool { return _.entries.items[file].is_second_form; }
    fn is_data(file: FileId): bool { return _.kind(file).is_data(); }
    fn loader(file: FileId): Loader { return _.entries.items[file].loader; }
    fn byte_count(file: FileId): u64 { return _.entries.items[file].byte_count; }
    fn public_path(file: FileId): []const u8 { return _.entries.items[file].public_path.items; }
    fn diagnostic_path(file: FileId): []const u8 { return _.entries.items[file].diagnostic_path.items; }
    fn levels_above_root_val(): usize { return _.levels_above_root; }

    fn root_of_executable_path(): ([]const u8)? {
        if (r := _.root_of_executable) return r.items;
        return null;
    }

    fn module_paths(file: FileId): ModulePaths {
        const entry = &_.entries.items[file];
        return ModulePaths{ public_path: entry.public_path.items, display_path: entry.display_path.items };
    }

    fn path_in_stack_traces(file: FileId): []const u8 {
        const mp = _.module_paths(file);
        const on_disk = _.diagnostic_path(file);
        if (_.root_of_executable_path() == null) {
            if (is_absolute_path(on_disk)) return on_disk;
            return mp.display_path;
        }
        if (is_absolute_path(mp.display_path)) return mp.public_path;
        return mp.display_path;
    }

    fn is_in_coverage_report(file: FileId): bool {
        const path = _.diagnostic_path(file);
        return _.kind(file).is_program()
            && std.mem.indexOf(u8, path, "/node_modules/") == null
            && std.mem.indexOf(u8, path, "\\node_modules\\") == null;
    }

    fn find_source_path(file: FileId): ([]const u8)? {
        const entry = &_.entries.items[file];
        if (_.hides_source_paths || is_name_of_text(entry.diagnostic_path.items)) return null;
        if (std.mem.eql(u8, entry.diagnostic_path.items, entry.public_path.items)) return null;
        return entry.diagnostic_path.items;
    }

    fn has_source_path(file: FileId): bool { return _.find_source_path(file) != null; }

    fn source_path(*_, file: FileId): ([]const u8)? {
        const path = _.find_source_path(file) ?? return null;
        _.holds_source_paths_flag = true;
        return path;
    }

    fn find_files_left_on_disk(*_, files: *const FilesView, may_be_embedded: MayBeEmbeddedFn, ctx: *const void)! {
        if (!_.hides_source_paths) return;
        const root = _.root_of_executable_path() ?? return;
        let loaded_as_code = std.StringHashMap(void).init(_.allocator);
        defer loaded_as_code.deinit();
        for (file of files.compiled_files) {
            if (comp := files.compiled(file)) {
                let si: usize = 0;
                while (si < comp.import_sites.len && si < comp.code_answers.len) : (si += 1) {
                    if (comp.import_sites[si].kind != .LoadsModule) continue;
                    switch (comp.code_answers[si]) {
                        .File target => { if (_.kind(target).is_program()) loaded_as_code.put(files.path_of(target), undefined)?; },
                        .ComputedModules list => {
                            for (target of list) {
                                if (_.kind(target).is_program()) loaded_as_code.put(files.path_of(target), undefined)?;
                            }
                        },
                        .None => {},
                    }
                }
            }
        }
        _.files_left_on_disk.clearRetainingCapacity();
        let fi: u32 = 0;
        while (fi < _.entries.items.len) : (fi += 1) {
            const entry = &_.entries.items[fi];
            const has_ending = path_extension(entry.diagnostic_path.items).len > 0;
            const is_module = has_ending && (is_code_loader(entry.loader) || entry.loader == LOADER_JSON);
            let is_ep = false;
            for (ep of _.entry_points.items) { if (ep.file == fi) { is_ep = true; break; } }
            if (!is_module && !loaded_as_code.contains(files.path_of(fi))
                && !std.mem.startsWith(u8, entry.public_path.items, root)
                && !may_be_embedded(ctx, entry.diagnostic_path.items) && !is_ep)
            {
                _.files_left_on_disk.append(fi)?;
            }
        }
    }

    fn is_path_of_file_left_on_disk(name: []const u8, file: FileId): bool {
        let lo: usize = 0;
        let hi: usize = _.files_left_on_disk.items.len;
        let found = false;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.files_left_on_disk.items[mid] == file) { found = true; break; }
            if (_.files_left_on_disk.items[mid] < file) lo = mid + 1 else hi = mid;
        }
        return found && is_absolute_path(name)
            && std.mem.eql(u8, path_basename(name), path_basename(_.diagnostic_path(file)));
    }

    fn note_source_paths_at_run_time(*_) { _.holds_source_paths_flag = !_.hides_source_paths; }
    fn holds_source_paths(): bool { return _.holds_source_paths_flag; }
    fn entry_points_slice(): []const EntryPoint { return _.entry_points.items; }
    fn found_entry_point_count_val(): usize { return _.found_entry_point_count; }

    fn is_entry_point_found_by_computed_name(file: FileId): bool {
        for (f of _.entry_points_found_by_computed_names.items) { if (f == file) return true; }
        return false;
    }

    fn runtime_module_file(module: RuntimeModule): FileId? {
        let lo: usize = 0;
        let hi: usize = _.runtime_module_files.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.runtime_module_files.items[mid].module;
            if (cur == module) return _.runtime_module_files.items[mid].file;
            if (cur < module) lo = mid + 1 else hi = mid;
        }
        return null;
    }

    fn runtime_module_files_slice(): []const RuntimeModuleFile { return _.runtime_module_files.items; }
    fn modules_named_at_run_time_slice(): []const RuntimeModule { return _.modules_named_at_run_time.items; }
    fn web_assembly_files_slice(): []const FileId { return _.web_assembly_files.items; }

    fn runtime_function(file: FileId, export_name: []const u8): RuntimeFunction? {
        const entry = &_.entries.items[file];
        switch (entry.kind) {
            .RuntimeFunctions => return find_runtime_function(_.manifest, _.compiler_fns, entry.public_path.items, export_name),
            else => return null,
        }
    }
}
