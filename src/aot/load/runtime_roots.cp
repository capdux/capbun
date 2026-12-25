// Source: bun-v1.5.0 src/aot/load/runtime_roots.rs | Eco: decouple

pub type FileId = u32; pub type HostModuleId = u16; pub type BuiltinId = u32;
pub type RuntimeModule = u16; pub type RuntimeFunction = u16; pub type Loader = u8;
pub type Platforms = u32; pub type RoadsToNamespaces = u32;

pub const ROADS_EMPTY: RoadsToNamespaces = 0;
pub const ROADS_ALL: RoadsToNamespaces = 0xFFFF_FFFF;
pub const MODULE_FLAG_HAS_SOURCE: u32 = 1 << 0;
pub const LOADER_NAPI: Loader = 12;
pub const LOADER_JS: Loader = 1;
pub const LOADER_TS: Loader = 3;

pub const BUILTIN_BUN_SQL: BuiltinId = 100;
pub const BUILTIN_WARNINGS_OF_REJECTIONS: BuiltinId = 101;
pub const BUILTIN_INTERPRETED_FILES: BuiltinId = 102;
pub const BUILTIN_INTERPRETED_ASYNC_FILES: BuiltinId = 103;
pub const BUILTIN_MODULE_LOADER_OF_TEST_RUNS: BuiltinId = 104;

pub const RUNTIME_MOD_NODE_CLUSTER: RuntimeModule = 10;
pub const RUNTIME_MOD_NODE_EVENTS: RuntimeModule = 11;
pub const RUNTIME_MOD_NODE_PATH: RuntimeModule = 12;
pub const RUNTIME_MOD_NODE_PATH_POSIX: RuntimeModule = 13;
pub const RUNTIME_MOD_NODE_PATH_WIN32: RuntimeModule = 14;
pub const RUNTIME_MOD_NODE_WORKER_THREADS: RuntimeModule = 15;
pub const RUNTIME_MOD_NODE_OS: RuntimeModule = 16;
pub const RUNTIME_MOD_NODE_TTY: RuntimeModule = 17;
pub const RUNTIME_MOD_NODE_FS: RuntimeModule = 18;
pub const RUNTIME_MOD_NODE_ZLIB: RuntimeModule = 19;
pub const RUNTIME_MOD_NODE_PROCESS: RuntimeModule = 20;
pub const RUNTIME_MOD_BUN_JSC: RuntimeModule = 21;

pub const FILES_IN_CHUNK: usize = 256;

pub enum Feature: u8 { Sql, Other }
pub enum SourceDialect: u8 { Program, Runtime }
pub enum ExternalKind: u8 { UncompiledCode, External, Other }
pub enum HostLoaderKind: u8 { None, LoaderNapi, LoaderOther }
pub enum ModuleObjectUse: u8 { Local, Escaped }
pub enum ModuleObjectOwner: u8 { EntryPoint, NonEntryPoint }
pub enum WorkerConstructorUse: u8 {
    None, Named, HandedOn,
    fn is_named(): bool { return _ != .None; }
}

pub struct AotOptions {
    runs_tests: bool = false,
    checks_only: bool = false,
    warns_of_rejections: bool = false,
    features_of_embedded_options: []const Feature = "",
}

pub struct RuntimeFunctionData { platforms: Platforms = 0 }
pub struct ModuleData { flags: u32 = 0 }
pub struct ExportRead { module: RuntimeModule, name: []const u8 }
pub struct NamedModuleEntry { module: RuntimeModule }
pub struct ModuleObjectMention { object_use: ModuleObjectUse, owner: ModuleObjectOwner }

pub struct AsksOfText {
    roads_to_namespaces: RoadsToNamespaces = ROADS_EMPTY,
    flags: u32 = 0,
    fn add(*_, other: *const AsksOfText) {
        _.roads_to_namespaces |= other.roads_to_namespaces;
        _.flags |= other.flags;
    }
}

pub struct RuntimeUses {
    modules: std.array_list.Managed(RuntimeModule),
    modules_read_whole: std.array_list.Managed(RuntimeModule),
    exports_read: std.array_list.Managed(ExportRead),
    functions: std.array_list.Managed(RuntimeFunction),
    lets_in_what_nobody_names: bool,
    asks: AsksOfText,

    static fn init(allocator: std.mem.Allocator): RuntimeUses {
        return RuntimeUses{
            modules: std.array_list.Managed(RuntimeModule).init(allocator),
            modules_read_whole: std.array_list.Managed(RuntimeModule).init(allocator),
            exports_read: std.array_list.Managed(ExportRead).init(allocator),
            functions: std.array_list.Managed(RuntimeFunction).init(allocator),
            lets_in_what_nobody_names: false,
            asks: AsksOfText{},
        };
    }

    fn has_module_of_host(): bool {
        return _.modules.items.len > 0 || _.modules_read_whole.items.len > 0;
    }

    ~init() {
        _.modules.deinit();
        _.modules_read_whole.deinit();
        _.exports_read.deinit();
        _.functions.deinit();
    }
}

pub struct Mentions {
    mentioned: []const BuiltinId,
    exposed: []const BuiltinId,
    dialect: SourceDialect = .Program,
}

pub struct RuntimeTable {
    module_entries: []const ModuleData,
    function_entries: []const RuntimeFunctionData,
    unseen_modules: []const RuntimeModule,
    unseen_functions: []const RuntimeFunction,
    start_modules: []const RuntimeModule,
    start_functions: []const RuntimeFunction,
    native_handed_out_modules: []const RuntimeModule,
    native_handed_out_functions: []const RuntimeFunction,

    fn exists_on(function: RuntimeFunction, platform: Platforms): bool {
        const idx: usize = function;
        if (idx < _.function_entries.len) {
            return (_.function_entries[idx].platforms & platform) == platform;
        }
        return false;
    }

    fn has_source(module: RuntimeModule): bool {
        const idx: usize = module;
        if (idx < _.module_entries.len) {
            return (_.module_entries[idx].flags & MODULE_FLAG_HAS_SOURCE) != 0;
        }
        return false;
    }

    fn module_by_specifier(spec: []const u8): RuntimeModule? {
        if (std.mem.eql(u8, spec, "node:worker_threads")) return RUNTIME_MOD_NODE_WORKER_THREADS;
        if (std.mem.eql(u8, spec, "node:os")) return RUNTIME_MOD_NODE_OS;
        if (std.mem.eql(u8, spec, "node:fs")) return RUNTIME_MOD_NODE_FS;
        if (std.mem.eql(u8, spec, "node:tty")) return RUNTIME_MOD_NODE_TTY;
        if (std.mem.eql(u8, spec, "node:zlib")) return RUNTIME_MOD_NODE_ZLIB;
        if (std.mem.eql(u8, spec, "node:process")) return RUNTIME_MOD_NODE_PROCESS;
        if (std.mem.eql(u8, spec, "node:cluster")) return RUNTIME_MOD_NODE_CLUSTER;
        if (std.mem.eql(u8, spec, "node:events")) return RUNTIME_MOD_NODE_EVENTS;
        if (std.mem.eql(u8, spec, "node:path")) return RUNTIME_MOD_NODE_PATH;
        return null;
    }

    fn uses_of_mentions(allocator: std.mem.Allocator, mentions: *const Mentions, platform: Platforms): RuntimeUses! {
        * = platform;
        let out = RuntimeUses.init(allocator);
        errdefer out.~init();
        if (mentions.mentioned.len > 0 || mentions.exposed.len > 0) {
            out.modules.appendSlice(_.start_modules)?;
            out.functions.appendSlice(_.start_functions)?;
            for (b of mentions.mentioned) {
                if (b == BUILTIN_BUN_SQL) {
                    out.lets_in_what_nobody_names = true;
                }
            }
        }
        return out;
    }

    fn uses_of_asks(allocator: std.mem.Allocator, asks: *const AsksOfText, platform: Platforms): RuntimeUses! {
        * = platform;
        let out = RuntimeUses.init(allocator);
        errdefer out.~init();
        if (asks.roads_to_namespaces != ROADS_EMPTY || asks.flags != 0) {
            out.functions.appendSlice(_.start_functions)?;
            if (asks.roads_to_namespaces == ROADS_ALL) {
                out.modules.appendSlice(_.start_modules)?;
            }
        }
        return out;
    }

    fn uses_of_unseen_code(allocator: std.mem.Allocator, platform: Platforms): RuntimeUses! {
        * = platform;
        let out = RuntimeUses.init(allocator);
        errdefer out.~init();
        out.modules.appendSlice(_.unseen_modules)?;
        out.functions.appendSlice(_.unseen_functions)?;
        return out;
    }

    fn uses_of_native_modules_handed_out(
        allocator: std.mem.Allocator,
        named: []const RuntimeModule,
        platform: Platforms,
    ): RuntimeUses! {
        * = platform;
        let out = RuntimeUses.init(allocator);
        errdefer out.~init();
        if (named.len > 0) {
            out.modules.appendSlice(_.native_handed_out_modules)?;
            out.functions.appendSlice(_.native_handed_out_functions)?;
        }
        return out;
    }
}

pub union(enum) CodeAnswer {
    HostModule: HostModuleId,
    External: ExternalKind,
    Other: void,
}

pub struct CompiledFile {
    loader: Loader = LOADER_TS,
    implied_answers: []const CodeAnswer = "",
    code_answers: []const CodeAnswer = "",
}

pub struct NamedLoadsSummary {
    may_go_to_loader_of_host: bool = false,
    known_name_may_go_to_loader_of_host: bool = false,
}

pub struct FileContentsSummary {
    names: NamedLoadsSummary = NamedLoadsSummary{},
}

pub struct BuiltinUsesSummary {
    called_functions: []const RuntimeFunction = "",
    loaded_modules: []const RuntimeModule = "",
    module_object_mentions: []const ModuleObjectMention = "",
    uses_modules: []const RuntimeModule = "",
    uses_modules_read_whole: []const RuntimeModule = "",
    uses_exports_read: []const ExportRead = "",
    uses_functions: []const RuntimeFunction = "",
    lets_in_what_nobody_names: bool = false,
    asks: AsksOfText = AsksOfText{},

    fn has_module_of_host(): bool {
        return _.uses_modules.len > 0 || _.uses_modules_read_whole.len > 0;
    }
}

pub struct ParsedSource {
    builtins: BuiltinUsesSummary,
    contents: FileContentsSummary,
    named_modules: []const NamedModuleEntry = "",
}

pub struct ModuleInfo { file_name: []const u8 = "" }

pub struct FilesView {
    compiled_file_ids: []const FileId,
    compiled_files: []const CompiledFile?,
    sources: []const ParsedSource?,
    modules: []const ModuleInfo,
    host_modules: []const HostModuleId,
    unknown_name_library_modules: []const RuntimeModule,

    fn compiled(file: FileId): CompiledFile? {
        const idx: usize = file;
        return if (idx < _.compiled_files.len) _.compiled_files[idx] else null;
    }

    fn parsed(file: FileId): ParsedSource? {
        const idx: usize = file;
        return if (idx < _.sources.len) _.sources[idx] else null;
    }

    fn module_file_name(file: FileId): []const u8 {
        const idx: usize = file;
        return if (idx < _.modules.len) _.modules[idx].file_name else "";
    }
}

pub struct ProgramContentsView {
    worker_constructor: WorkerConstructorUse = .None,
    loads_by_unknown_name: bool = false,
    loads_by_unknown_path: bool = false,
    mocks_any_module: bool = false,
    stores_loader_functions: bool = false,
    any_module_loads_again: bool = false,
}

pub struct RuntimeModulePathEntry { module: RuntimeModule, path: []const u8 }
pub struct RuntimeFunctionPathEntry { function: RuntimeFunction, path: []const u8 }

pub struct RuntimeModulesView {
    declaration_paths: []const []const u8,
    module_paths: []const RuntimeModulePathEntry,
    function_paths: []const RuntimeFunctionPathEntry,
    function_files_without_ids: []const []const u8,

    fn module_path(module: RuntimeModule): ([]const u8)? {
        for (entry of _.module_paths) {
            if (entry.module == module) return entry.path;
        }
        return null;
    }

    fn function_file_path(function: RuntimeFunction): ([]const u8)? {
        for (entry of _.function_paths) {
            if (entry.function == function) return entry.path;
        }
        return null;
    }
}

pub struct OwnedPath {
    bytes: std.array_list.Managed(u8),

    static fn copy_from(allocator: std.mem.Allocator, src: []const u8): OwnedPath! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(src)?;
        return OwnedPath{ bytes: buf };
    }

    fn slice(): []const u8 { return _.bytes.items; }
    ~init() { _.bytes.deinit(); }
}

pub struct RuntimeRoots {
    paths: std.array_list.Managed(OwnedPath),
    host_loaded_modules: std.array_list.Managed(RuntimeModule),
    modules_named_at_run_time: std.array_list.Managed(RuntimeModule),
    imports_cluster: bool,
    loads_events: bool,
    loads_path: bool,
    imports_uncompiled_code: bool,
    asks: RuntimeUses,
    holds_what_unseen_code_finds: bool,
    holds_it_for_uses_of_files_alone: bool,
    is_held_only_for_loads_by_unknown_names: bool,
    keeps_code_without_names: bool,
    may_ask_module_loader: bool,

    ~init() {
        for (*p of _.paths.items) { p.~init(); }
        _.paths.deinit(); _.host_loaded_modules.deinit(); _.modules_named_at_run_time.deinit(); _.asks.~init();
    }
}

/// Whether the run may interpret a file.
pub fn may_interpret_files(options: *const AotOptions): bool { return options.runs_tests && !options.checks_only; }

pub struct StartOfRun { keeps_code_without_names: bool = false, stays_in_compiled_files: bool = false, may_ask_module_loader: bool = false }

pub fn builtins_used_at_start(allocator: std.mem.Allocator, options: *const AotOptions, start: StartOfRun): std.array_list.Managed(BuiltinId)! {
    let out = std.array_list.Managed(BuiltinId).init(allocator);
    errdefer out.deinit();
    for (feature of options.features_of_embedded_options) {
        if (feature == .Sql) { out.append(BUILTIN_BUN_SQL)?; }
    }
    if (options.warns_of_rejections) { out.append(BUILTIN_WARNINGS_OF_REJECTIONS)?; }
    const interprets_files = may_interpret_files(options) && !start.stays_in_compiled_files;
    if (interprets_files) { out.append(BUILTIN_INTERPRETED_FILES)?; }
    if (interprets_files && start.keeps_code_without_names) { out.append(BUILTIN_INTERPRETED_ASYNC_FILES)?; }
    if (may_interpret_files(options) && start.may_ask_module_loader) { out.append(BUILTIN_MODULE_LOADER_OF_TEST_RUNS)?; }
    return out;
}

pub fn uses_of_what_start_reads(allocator: std.mem.Allocator, tbl: *const RuntimeTable, used_at_start: []const BuiltinId, platform: Platforms): RuntimeUses! {
    const handed = Mentions{ mentioned: used_at_start, exposed: used_at_start, dialect: .Program };
    return tbl.uses_of_mentions(allocator, &handed, platform);
}

pub struct FurtherLibraryCode {
    used_at_start: []const BuiltinId = "", may_interpret_files: bool = false, leaves_compiled_files: bool = false,
    serves_unseen_code: bool = false, loads_code_from_disk: bool = false, has_file_that_asks_for_it: bool = false,
}

fn loader_by_name(file_name: []const u8): Loader {
    if (std.mem.endsWith(u8, file_name, ".node")) return LOADER_NAPI;
    if (std.mem.endsWith(u8, file_name, ".ts") || std.mem.endsWith(u8, file_name, ".tsx")) return LOADER_TS;
    if (std.mem.endsWith(u8, file_name, ".js") || std.mem.endsWith(u8, file_name, ".jsx")) return LOADER_JS;
    return 0;
}

fn host_loader_kind(loader: Loader): HostLoaderKind {
    if (loader == LOADER_NAPI) return .LoaderNapi;
    if (loader == 0) return .None;
    return .LoaderOther;
}

fn requested_loader(loader: Loader, file_name: []const u8): Loader {
    return if (loader != 0) loader else loader_by_name(file_name);
}

fn is_script_loader(loader: Loader): bool {
    return loader == LOADER_JS || loader == LOADER_TS;
}

fn is_uncompiled_code(answer: CodeAnswer): bool {
    switch (answer) {
        .External kind => return kind == .UncompiledCode,
        .HostModule, .Other => return false,
    }
}

fn to_runtime_module(id: HostModuleId): RuntimeModule {
    return id;
}

fn implied_module(answer: CodeAnswer): RuntimeModule? {
    switch (answer) {
        .HostModule id => return to_runtime_module(id),
        .External, .Other => return null,
    }
}

fn contains_u16(items: []const u16, target: u16): bool {
    for (v of items) { if (v == target) return true; }
    return false;
}

fn append_unique_u16(list: *std.array_list.Managed(u16), val: u16)! {
    if (!contains_u16(list.items, val)) {
        list.append(val)?;
    }
}

fn sort_and_dedup_u16(list: *std.array_list.Managed(u16)) {
    let items = list.items;
    if (items.len <= 1) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1] > key) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < items.len) : (read_idx += 1) {
        if (items[read_idx] != items[write_idx - 1]) {
            items[write_idx] = items[read_idx];
            write_idx += 1;
        }
    }
    list.shrinkRetainingCapacity(write_idx);
}

struct RootsOfFiles {
    host_loaded: std.array_list.Managed(RuntimeModule),
    functions: std.array_list.Managed(RuntimeFunction),
    named: std.array_list.Managed(RuntimeModule),
    asks_of_texts: AsksOfText,
    imports_uncompiled_code: bool,
    asks_module_of_host: bool,
    lets_in_what_nobody_names: bool,
    lets_it_in_beside_uses_of_files: bool,
    may_go_to_loader_of_host: bool,
    known_name_may_go_to_loader_of_host: bool,
    holds_data_file: bool,

    static fn init(allocator: std.mem.Allocator): RootsOfFiles {
        return RootsOfFiles{
            host_loaded: std.array_list.Managed(RuntimeModule).init(allocator),
            functions: std.array_list.Managed(RuntimeFunction).init(allocator),
            named: std.array_list.Managed(RuntimeModule).init(allocator),
            asks_of_texts: AsksOfText{},
            imports_uncompiled_code: false,
            asks_module_of_host: false,
            lets_in_what_nobody_names: false,
            lets_it_in_beside_uses_of_files: false,
            may_go_to_loader_of_host: false,
            known_name_may_go_to_loader_of_host: false,
            holds_data_file: false,
        };
    }

    ~init() {
        _.host_loaded.deinit();
        _.functions.deinit();
        _.named.deinit();
    }

    fn add_file(*_, application: *const FilesView, tbl: *const RuntimeTable, file: FileId)! {
        const fname = application.module_file_name(file);
        if (loader_by_name(fname) == LOADER_NAPI) {
            _.lets_it_in_beside_uses_of_files = true;
        }
        if (compiled := application.compiled(file)) {
            const ldr = requested_loader(compiled.loader, fname);
            if (!is_script_loader(ldr)) {
                _.holds_data_file = true;
            }
            if (host_loader_kind(compiled.loader) == .LoaderNapi) {
                _.lets_it_in_beside_uses_of_files = true;
            }
            for (ans of compiled.implied_answers) {
                if (mod_id := implied_module(ans)) {
                    append_unique_u16(&_.host_loaded, mod_id)?;
                }
            }
            for (ans of compiled.code_answers) {
                if (is_uncompiled_code(ans)) {
                    _.imports_uncompiled_code = true;
                }
                if (mod_id := implied_module(ans)) {
                    if (tbl.has_source(mod_id)) {
                        _.asks_module_of_host = true;
                    }
                }
            }
        }
        if (source := application.parsed(file)) {
            for (fn_id of source.builtins.called_functions) {
                append_unique_u16(&_.functions, fn_id)?;
            }
            for (mod_id of source.builtins.loaded_modules) {
                append_unique_u16(&_.host_loaded, mod_id)?;
            }
            for (entry of source.named_modules) {
                _.named.append(entry.module)?;
            }
            if (source.builtins.lets_in_what_nobody_names) {
                _.lets_in_what_nobody_names = true;
            }
            const names = source.contents.names;
            _.may_go_to_loader_of_host = _.may_go_to_loader_of_host || names.may_go_to_loader_of_host;
            _.known_name_may_go_to_loader_of_host = _.known_name_may_go_to_loader_of_host || names.known_name_may_go_to_loader_of_host;
            if (source.builtins.has_module_of_host()) {
                _.asks_module_of_host = true;
            }
            _.asks_of_texts.add(&source.builtins.asks);
        }
    }
}

/// `module.exports(x)` hands the module's object on, and who sees it finds `Function` by its constructor.
pub fn find_roads_by_module_objects(application: *const FilesView): RoadsToNamespaces {
    for (file of application.compiled_file_ids) {
        if (source := application.parsed(file)) {
            for (mention of source.builtins.module_object_mentions) {
                if (mention.object_use == .Escaped && mention.owner != .EntryPoint) {
                    return ROADS_ALL;
                }
            }
        }
    }
    return ROADS_EMPTY;
}

pub fn collect_runtime_roots(
    allocator: std.mem.Allocator,
    application: *const FilesView,
    contents: *const ProgramContentsView,
    runtime_modules: *const RuntimeModulesView,
    tbl: *const RuntimeTable,
    platform: Platforms,
    further: FurtherLibraryCode,
): RuntimeRoots! {
    let used_at_start = uses_of_what_start_reads(allocator, tbl, further.used_at_start, platform)?;
    let host_loaded = std.array_list.Managed(RuntimeModule).init(allocator);
    errdefer host_loaded.deinit();
    for (m of used_at_start.modules.items) { append_unique_u16(&host_loaded, m)?; }

    let functions = std.array_list.Managed(RuntimeFunction).init(allocator);
    errdefer functions.deinit();
    for (f of used_at_start.functions.items) { append_unique_u16(&functions, f)?; }

    let imports_uncompiled_code = false;
    let asks_module_of_host = used_at_start.has_module_of_host();
    let named = std.array_list.Managed(RuntimeModule).init(allocator);
    errdefer named.deinit();
    let lets_in_what_nobody_names = further.has_file_that_asks_for_it;
    let lets_it_in_beside_uses_of_files = used_at_start.lets_in_what_nobody_names;
    let may_go_to_loader_of_host = false;
    let known_name_may_go_to_loader_of_host = false;
    let holds_data_file = false;
    let asks_of_texts = used_at_start.asks;

    const total = application.compiled_file_ids.len;
    let offset: usize = 0;
    while (offset < total) : (offset += FILES_IN_CHUNK) {
        const end = @min(offset + FILES_IN_CHUNK, total);
        let chunk_roots = RootsOfFiles.init(allocator);
        let ci: usize = offset;
        while (ci < end) : (ci += 1) {
            chunk_roots.add_file(application, tbl, application.compiled_file_ids[ci])?;
        }
        for (m of chunk_roots.host_loaded.items) { append_unique_u16(&host_loaded, m)?; }
        for (f of chunk_roots.functions.items) { append_unique_u16(&functions, f)?; }
        named.appendSlice(chunk_roots.named.items)?;
        asks_of_texts.add(&chunk_roots.asks_of_texts);
        imports_uncompiled_code = imports_uncompiled_code || chunk_roots.imports_uncompiled_code;
        asks_module_of_host = asks_module_of_host || chunk_roots.asks_module_of_host;
        lets_in_what_nobody_names = lets_in_what_nobody_names || chunk_roots.lets_in_what_nobody_names;
        lets_it_in_beside_uses_of_files = lets_it_in_beside_uses_of_files || chunk_roots.lets_it_in_beside_uses_of_files;
        may_go_to_loader_of_host = may_go_to_loader_of_host || chunk_roots.may_go_to_loader_of_host;
        known_name_may_go_to_loader_of_host = known_name_may_go_to_loader_of_host || chunk_roots.known_name_may_go_to_loader_of_host;
        holds_data_file = holds_data_file || chunk_roots.holds_data_file;
    }

    asks_of_texts.roads_to_namespaces |= find_roads_by_module_objects(application);
    const is_needed_without_loads_by_unknown_names =
        lets_it_in_beside_uses_of_files || known_name_may_go_to_loader_of_host;
    lets_it_in_beside_uses_of_files = lets_it_in_beside_uses_of_files || may_go_to_loader_of_host;
    lets_in_what_nobody_names = lets_in_what_nobody_names || lets_it_in_beside_uses_of_files;

    named.appendSlice(application.unknown_name_library_modules)?;
    sort_and_dedup_u16(&named);
    for (m of named.items) {
        if (tbl.has_source(m)) { asks_module_of_host = true; }
        append_unique_u16(&host_loaded, m)?;
    }

    if (further.serves_unseen_code
        || imports_uncompiled_code
        || (further.loads_code_from_disk && contents.loads_by_unknown_path))
    {
        if (wt := tbl.module_by_specifier("node:worker_threads")) {
            append_unique_u16(&host_loaded, wt)?;
        }
    }

    const is_held_whatever_texts_ask = further.serves_unseen_code
        || imports_uncompiled_code
        || asks_module_of_host
        || contents.worker_constructor.is_named()
        || contents.loads_by_unknown_name
        || contents.loads_by_unknown_path
        || lets_in_what_nobody_names;

    let answered = if (is_held_whatever_texts_ask)
        RuntimeUses.init(allocator)
    else
        tbl.uses_of_asks(allocator, &asks_of_texts, platform)?;

    for (f of answered.functions.items) { append_unique_u16(&functions, f)?; }
    for (m of answered.modules.items) { append_unique_u16(&host_loaded, m)?; }
    if (answered.has_module_of_host()) { asks_module_of_host = true; }

    const is_held_otherwise = further.serves_unseen_code
        || imports_uncompiled_code
        || asks_module_of_host
        || contents.worker_constructor.is_named()
        || is_needed_without_loads_by_unknown_names;

    let asks_probe = tbl.uses_of_asks(allocator, &asks_of_texts, platform)?;
    const is_held_only_for_loads_by_unknown_names = !is_held_otherwise
        && (contents.loads_by_unknown_name || contents.loads_by_unknown_path)
        && !asks_probe.has_module_of_host();

    const loads_more_code = further.serves_unseen_code
        || imports_uncompiled_code
        || contents.worker_constructor.is_named()
        || contents.loads_by_unknown_name
        || contents.loads_by_unknown_path;
    const keeps_code_without_names = loads_more_code || asks_module_of_host;
    const may_ask_module_loader = loads_more_code
        || holds_data_file
        || further.leaves_compiled_files
        || lets_it_in_beside_uses_of_files
        || contents.mocks_any_module
        || contents.stores_loader_functions
        || contents.any_module_loads_again;

    if (further.may_interpret_files && (further.leaves_compiled_files || imports_uncompiled_code)) {
        const interp_ids: [1]BuiltinId = [BUILTIN_INTERPRETED_FILES];
        let interpreter = uses_of_what_start_reads(allocator, tbl, interp_ids[0..1], platform)?;
        for (f of interpreter.functions.items) { append_unique_u16(&functions, f)?; }
        if (keeps_code_without_names) {
            const async_ids: [1]BuiltinId = [BUILTIN_INTERPRETED_ASYNC_FILES];
            let of_async = uses_of_what_start_reads(allocator, tbl, async_ids[0..1], platform)?;
            for (f of of_async.functions.items) { append_unique_u16(&functions, f)?; }
        }
    }

    const holds_what_unseen_code_finds = keeps_code_without_names || lets_in_what_nobody_names;
    let without_names = if (holds_what_unseen_code_finds)
        tbl.uses_of_unseen_code(allocator, platform)?
    else
        RuntimeUses.init(allocator);
    for (m of without_names.modules.items) { append_unique_u16(&host_loaded, m)?; }
    for (f of without_names.functions.items) { append_unique_u16(&functions, f)?; }

    let asks = if (holds_what_unseen_code_finds)
        RuntimeUses.init(allocator)
    else
        collect_asks(allocator, application, named.items, host_loaded.items, &answered)?;
    errdefer asks.~init();

    // Filter functions to those existing on the target platform
    let write_fn: usize = 0;
    for (fn_id of functions.items) {
        if (tbl.exists_on(fn_id, platform)) {
            functions.items[write_fn] = fn_id;
            write_fn += 1;
        }
    }
    functions.shrinkRetainingCapacity(write_fn);

    let handed_out = tbl.uses_of_native_modules_handed_out(allocator, named.items, platform)?;
    for (m of handed_out.modules.items) { append_unique_u16(&host_loaded, m)?; }
    for (m of handed_out.modules_read_whole.items) { append_unique_u16(&host_loaded, m)?; }
    for (exp of handed_out.exports_read.items) { append_unique_u16(&host_loaded, exp.module)?; }
    for (f of handed_out.functions.items) {
        if (tbl.exists_on(f, platform)) { append_unique_u16(&functions, f)?; }
    }

    sort_and_dedup_u16(&host_loaded);

    let modules = std.array_list.Managed(RuntimeModule).init(allocator);
    errdefer modules.deinit();
    for (hm of application.host_modules) { modules.append(to_runtime_module(hm))?; }
    modules.appendSlice(named.items)?;
    const imports_cluster = contains_u16(modules.items, RUNTIME_MOD_NODE_CLUSTER);
    modules.appendSlice(host_loaded.items)?;
    const loads_events = contains_u16(modules.items, RUNTIME_MOD_NODE_EVENTS);
    const loads_path = contains_u16(modules.items, RUNTIME_MOD_NODE_PATH)
        || contains_u16(modules.items, RUNTIME_MOD_NODE_PATH_POSIX)
        || contains_u16(modules.items, RUNTIME_MOD_NODE_PATH_WIN32);

    let paths = order_root_paths(allocator, runtime_modules, move modules, functions.items)?;
    errdefer {
        for (*p of paths.items) { p.~init(); }
        paths.deinit();
    }

    return RuntimeRoots{
        paths: paths,
        host_loaded_modules: host_loaded,
        modules_named_at_run_time: named,
        imports_cluster: imports_cluster,
        loads_events: loads_events,
        loads_path: loads_path,
        imports_uncompiled_code: imports_uncompiled_code,
        asks: asks,
        holds_what_unseen_code_finds: holds_what_unseen_code_finds,
        holds_it_for_uses_of_files_alone: holds_what_unseen_code_finds
            && !keeps_code_without_names
            && !lets_it_in_beside_uses_of_files,
        is_held_only_for_loads_by_unknown_names: is_held_only_for_loads_by_unknown_names,
        keeps_code_without_names: keeps_code_without_names,
        may_ask_module_loader: may_ask_module_loader,
    };
}

fn collect_asks(
    allocator: std.mem.Allocator,
    application: *const FilesView,
    named: []const RuntimeModule,
    host_loaded: []const RuntimeModule,
    answered: *const RuntimeUses,
): RuntimeUses! {
    let asks = AsksBuilder.init(allocator);
    asks.add(answered)?;
    for (file of application.compiled_file_ids) {
        if (compiled := application.compiled(file)) {
            for (ans of compiled.code_answers) {
                if (mod_id := implied_module(ans)) {
                    asks.modules_read_whole.append(mod_id)?;
                }
            }
        }
        if (source := application.parsed(file)) {
            asks.add_summary(&source.builtins)?;
        }
    }
    asks.modules_read_whole.appendSlice(named)?;
    asks.modules.appendSlice(host_loaded)?;
    return asks.finish(allocator);
}

struct AsksBuilder {
    modules: std.array_list.Managed(RuntimeModule),
    modules_read_whole: std.array_list.Managed(RuntimeModule),
    exports_read: std.array_list.Managed(ExportRead),
    functions: std.array_list.Managed(RuntimeFunction),

    static fn init(allocator: std.mem.Allocator): AsksBuilder {
        return AsksBuilder{
            modules: std.array_list.Managed(RuntimeModule).init(allocator),
            modules_read_whole: std.array_list.Managed(RuntimeModule).init(allocator),
            exports_read: std.array_list.Managed(ExportRead).init(allocator),
            functions: std.array_list.Managed(RuntimeFunction).init(allocator),
        };
    }

    ~init() {
        _.modules.deinit();
        _.modules_read_whole.deinit();
        _.exports_read.deinit();
        _.functions.deinit();
    }

    fn add(*_, uses: *const RuntimeUses)! {
        _.modules.appendSlice(uses.modules.items)?;
        _.modules_read_whole.appendSlice(uses.modules_read_whole.items)?;
        _.exports_read.appendSlice(uses.exports_read.items)?;
        _.functions.appendSlice(uses.functions.items)?;
    }

    fn add_summary(*_, summary: *const BuiltinUsesSummary)! {
        _.modules.appendSlice(summary.uses_modules)?;
        _.modules_read_whole.appendSlice(summary.uses_modules_read_whole)?;
        _.exports_read.appendSlice(summary.uses_exports_read)?;
        _.functions.appendSlice(summary.uses_functions)?;
    }

    fn finish(move _, allocator: std.mem.Allocator): RuntimeUses! {
        let out = RuntimeUses.init(allocator);
        errdefer out.~init();
        out.modules.appendSlice(_.modules.items)?;
        out.modules.appendSlice(_.modules_read_whole.items)?;
        out.modules_read_whole.appendSlice(_.modules_read_whole.items)?;
        sort_and_dedup_u16(&out.modules);
        sort_and_dedup_u16(&out.modules_read_whole);

        out.exports_read.appendSlice(_.exports_read.items)?;
        sort_and_dedup_exports(&out.exports_read);

        out.functions.appendSlice(_.functions.items)?;
        sort_and_dedup_u16(&out.functions);
        return out;
    }
}

fn sort_and_dedup_exports(list: *std.array_list.Managed(ExportRead)) {
    let items = list.items;
    if (items.len <= 1) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0) {
            const prev = items[j - 1];
            const gt = if (prev.module != key.module)
                prev.module > key.module
            else
                std.mem.order(u8, prev.name, key.name) == .gt;
            if (!gt) break;
            items[j] = prev;
            j -= 1;
        }
        items[j] = key;
    }
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < items.len) : (read_idx += 1) {
        const cur = items[read_idx];
        const last = items[write_idx - 1];
        if (cur.module != last.module || !std.mem.eql(u8, cur.name, last.name)) {
            items[write_idx] = cur;
            write_idx += 1;
        }
    }
    list.shrinkRetainingCapacity(write_idx);
}

fn contains_path(paths: []const OwnedPath, candidate: []const u8): bool {
    for (p of paths) {
        if (std.mem.eql(u8, p.slice(), candidate)) return true;
    }
    return false;
}

fn sort_and_dedup_slices(list: *std.array_list.Managed([]const u8)) {
    let items = list.items;
    if (items.len <= 1) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && std.mem.order(u8, items[j - 1], key) == .gt) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < items.len) : (read_idx += 1) {
        if (!std.mem.eql(u8, items[read_idx], items[write_idx - 1])) {
            items[write_idx] = items[read_idx];
            write_idx += 1;
        }
    }
    list.shrinkRetainingCapacity(write_idx);
}

pub fn order_root_paths(
    allocator: std.mem.Allocator,
    runtime_modules: *const RuntimeModulesView,
    move modules: std.array_list.Managed(RuntimeModule),
    functions: []const RuntimeFunction,
): std.array_list.Managed(OwnedPath)! {
    let sorted_mods = modules;
    sort_and_dedup_u16(&sorted_mods);

    let fn_files = std.array_list.Managed([]const u8).init(allocator);
    defer fn_files.deinit();
    for (fn_id of functions) {
        if (path := runtime_modules.function_file_path(fn_id)) {
            fn_files.append(path)?;
        }
    }
    sort_and_dedup_slices(&fn_files);

    let roots = std.array_list.Managed(OwnedPath).init(allocator);
    errdefer {
        for (*p of roots.items) { p.~init(); }
        roots.deinit();
    }

    for (decl_path of runtime_modules.declaration_paths) {
        if (!contains_path(roots.items, decl_path)) {
            roots.append(OwnedPath.copy_from(allocator, decl_path)?)?;
        }
    }
    for (mod_id of sorted_mods.items) {
        if (mod_path := runtime_modules.module_path(mod_id)) {
            if (!contains_path(roots.items, mod_path)) {
                roots.append(OwnedPath.copy_from(allocator, mod_path)?)?;
            }
        }
    }
    for (fn_path of fn_files.items) {
        if (!contains_path(roots.items, fn_path)) {
            roots.append(OwnedPath.copy_from(allocator, fn_path)?)?;
        }
    }
    for (extra_path of runtime_modules.function_files_without_ids) {
        if (!contains_path(roots.items, extra_path)) {
            roots.append(OwnedPath.copy_from(allocator, extra_path)?)?;
        }
    }
    return roots;
}

/// Verification helpers mirroring the unit test invariants of runtime_roots.rs.
pub fn has_module_root(runtime_modules: *const RuntimeModulesView, roots: *const RuntimeRoots, module: RuntimeModule): bool {
    if (path := runtime_modules.module_path(module)) return contains_path(roots.paths.items, path);
    return false;
}

pub fn verify_roots_start_with_declarations(runtime_modules: *const RuntimeModulesView, roots: *const RuntimeRoots): bool {
    const decls = runtime_modules.declaration_paths;
    if (roots.paths.items.len < decls.len) return false;
    let i: usize = 0;
    while (i < decls.len) : (i += 1) {
        if (!std.mem.eql(u8, roots.paths.items[i].slice(), decls[i])) return false;
    }
    return true;
}

pub fn verify_roots_unique(roots: *const RuntimeRoots): bool {
    let i: usize = 0;
    while (i < roots.paths.items.len) : (i += 1) {
        let j: usize = i + 1;
        while (j < roots.paths.items.len) : (j += 1) {
            if (std.mem.eql(u8, roots.paths.items[i].slice(), roots.paths.items[j].slice())) return false;
        }
    }
    return true;
}

pub fn verify_host_loaded_sorted(roots: *const RuntimeRoots): bool {
    let i: usize = 1;
    while (i < roots.host_loaded_modules.items.len) : (i += 1) {
        if (roots.host_loaded_modules.items[i - 1] >= roots.host_loaded_modules.items[i]) return false;
    }
    return true;
}

pub fn verify_order_independence(
    allocator: std.mem.Allocator,
    runtime_modules: *const RuntimeModulesView,
    mods_a: []const RuntimeModule,
    mods_b: []const RuntimeModule,
    fns_a: []const RuntimeFunction,
    fns_b: []const RuntimeFunction,
): bool! {
    let list_a = std.array_list.Managed(RuntimeModule).init(allocator);
    list_a.appendSlice(mods_a)?;
    let roots_a = order_root_paths(allocator, runtime_modules, move list_a, fns_a)?;
    defer {
        for (*p of roots_a.items) { p.~init(); }
        roots_a.deinit();
    }

    let list_b = std.array_list.Managed(RuntimeModule).init(allocator);
    list_b.appendSlice(mods_b)?;
    let roots_b = order_root_paths(allocator, runtime_modules, move list_b, fns_b)?;
    defer {
        for (*p of roots_b.items) { p.~init(); }
        roots_b.deinit();
    }

    if (roots_a.items.len != roots_b.items.len) return false;
    let i: usize = 0;
    while (i < roots_a.items.len) : (i += 1) {
        if (!std.mem.eql(u8, roots_a.items[i].slice(), roots_b.items[i].slice())) return false;
    }
    return true;
}

pub fn verify_startup_roots(
    runtime_modules: *const RuntimeModulesView,
    tbl: *const RuntimeTable,
    roots: *const RuntimeRoots,
    startup_modules: []const RuntimeModule,
    startup_functions: []const RuntimeFunction,
    platform: Platforms,
): bool {
    for (mod_id of startup_modules) {
        if (!contains_u16(roots.host_loaded_modules.items, mod_id)) return false;
        if (runtime_modules.module_path(mod_id) != null) {
            if (!has_module_root(runtime_modules, roots, mod_id)) return false;
        }
    }
    for (fn_id of startup_functions) {
        if (!tbl.exists_on(fn_id, platform)) continue;
        if (path := runtime_modules.function_file_path(fn_id)) {
            if (!contains_path(roots.paths.items, path)) return false;
        } else {
            return false;
        }
    }
    return true;
}

pub fn verify_empty_program_invariants(
    runtime_modules: *const RuntimeModulesView,
    roots: *const RuntimeRoots,
): bool {
    return !roots.keeps_code_without_names
        && !roots.holds_what_unseen_code_finds
        && roots.host_loaded_modules.items.len == 0
        && roots.paths.items.len == runtime_modules.declaration_paths.len;
}

pub fn verify_only_for_unknown_names(roots: *const RuntimeRoots): bool {
    return roots.is_held_only_for_loads_by_unknown_names
        && roots.keeps_code_without_names
        && roots.holds_what_unseen_code_finds;
}

pub fn verify_worker_threads_loaded(
    runtime_modules: *const RuntimeModulesView,
    roots: *const RuntimeRoots,
): bool {
    const is_root = has_module_root(runtime_modules, roots, RUNTIME_MOD_NODE_WORKER_THREADS);
    const is_loaded = contains_u16(roots.host_loaded_modules.items, RUNTIME_MOD_NODE_WORKER_THREADS);
    return is_root == is_loaded && is_root;
}
