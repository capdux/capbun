// Source: bun-v1.5.0 src/aot/load/runtime_host.rs | Eco: decouple

pub type Platforms = u8;
pub type RuntimeModuleId = u16;
pub type ScriptKind = u8;
pub type ModuleDetection = u8;
pub type LoaderId = u8;

pub const MODULE_DETECTION_FORCE: ModuleDetection = 2;

pub enum CodeImportKind: u8 { EntryPoint, Import, Require }
pub enum ExternalKind: u8 { External, HostValue }
pub enum LanguageMembers: u8 { AskedOfText, Held }
pub enum RuntimeFileKind { Module: RuntimeModuleId, Functions, Declarations, Configuration }
pub enum RuntimeResolution { Module: RuntimeModuleId, HostValue }
pub enum SourceKind { Program, Data, RuntimeModule: RuntimeModuleId, RuntimeFunctions, TypesOnly }
pub enum HostResolution { Unclaimed, File: u32, External: []const u8, HostValue: []const u8 }

pub struct CodeRequest { kind: CodeImportKind, specifier: []const u8, importer: []const u8 }
pub struct ParseOptions { experimental_decorators: bool = false, module_detection: ModuleDetection = 0 }
pub struct CodeParseRequest { path: []const u8, options: ParseOptions, jsdoc: bool = false }
pub struct FinishedFile { file_id: u32, path: []const u8 }
pub struct ParsedFile { file_id: u32, path: []const u8 }
pub struct BuiltinNames { raw: u64 = 0 }
pub struct Manifest { raw: u64 = 0 }
pub struct ImportFollowEntry { file_id: u32, specifier: std.array_list.Managed(u8) }

pub struct CompileParseOptions {
    path: []const u8, script_kind: ScriptKind?, experimental_decorators: bool,
    every_file_is_a_module: bool, jsdoc: bool, accepts_legacy_octal: bool, ignores_pure_comments: bool,
}

pub struct ParsedSource {
    kind: SourceKind, loader: LoaderId, unlocked_count: usize = 0,
    static fn init(kind: SourceKind, loader: LoaderId): ParsedSource { return ParsedSource{ kind: kind, loader: loader }; }
    fn unlock(*_, ids: []const u32) { _.unlocked_count += ids.len; }
}

pub struct ParsedCode { hir_id: u32, host_values: []const u32, source: ParsedSource? }
pub struct BuiltinUseInput { names: *const BuiltinNames, platform: Platforms, replaced: []const u32, runs_tests: bool, language_members: LanguageMembers }
pub struct LoadInput { runtime_modules: *const RuntimeModules, manifest: *const Manifest, names: *const BuiltinNames, platform: Platforms }

pub struct DirEntries {
    files: std.array_list.Managed(std.array_list.Managed(u8)),
    dirs: std.array_list.Managed(std.array_list.Managed(u8)),
    static fn init(allocator: std.mem.Allocator): DirEntries {
        return DirEntries{
            files: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            dirs: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
        };
    }
    ~init() {
        for (*f of _.files.items) f.deinit();
        _.files.deinit();
        for (*d of _.dirs.items) d.deinit();
        _.dirs.deinit();
    }
}

pub struct LoadMessages {
    allocator: std.mem.Allocator,
    errors: std.array_list.Managed(std.array_list.Managed(u8)),
    static fn init(allocator: std.mem.Allocator): LoadMessages {
        return LoadMessages{ allocator: allocator, errors: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator) };
    }
    ~init() {
        for (*msg of _.errors.items) msg.deinit();
        _.errors.deinit();
    }
    fn report_internal_error(*_, message: []const u8)! {
        let buf = std.array_list.Managed(u8).init(_.allocator);
        errdefer buf.deinit();
        buf.appendSlice(message)?;
        _.errors.append(buf)?;
    }
}

pub struct ReachWhileLoading {
    active: bool = true,
    fn choose_imports(allocator: std.mem.Allocator, input: *const LoadInput, files: []const ParsedFile): std.array_list.Managed(ImportFollowEntry)! {
        * = input; * = files;
        return std.array_list.Managed(ImportFollowEntry).init(allocator);
    }
}

pub struct Disk {
    raw: u64 = 0,
    fn read(path: []const u8): ([]const u8)? { * = path; return null; }
    fn read_source(path: []const u8): []const u8 { * = path; return ""; }
    fn is_file(path: []const u8): bool { * = path; return false; }
    fn is_dir(path: []const u8): bool { * = path; return false; }
    fn entries(allocator: std.mem.Allocator, path: []const u8): DirEntries { * = path; return DirEntries.init(allocator); }
}

pub struct RuntimeModules {
    raw: u64 = 0,
    fn resolve_module(specifier: []const u8, importer: []const u8): RuntimeResolution? { * = specifier; * = importer; return null; }
    fn module_resolution(id: RuntimeModuleId): HostResolution { return HostResolution{ File: id }; }
    fn file_kind(path: []const u8): RuntimeFileKind? { * = path; return null; }
    fn read(path: []const u8): ([]const u8)? { * = path; return null; }
    fn is_seen_in_part(path: []const u8): bool { * = path; return false; }
    fn read_part_seen_by_every_file(path: []const u8): ([]const u8)? { * = path; return null; }
    fn is_seen_by_every_file(path: []const u8, position: u32): bool { * = path; * = position; return false; }
    fn is_directory(path: []const u8): bool { * = path; return false; }
    fn entries(allocator: std.mem.Allocator, path: []const u8): DirEntries? { * = allocator; * = path; return null; }
    fn is_seen_only_by_name(path: []const u8): bool { * = path; return false; }
}

pub fn is_host_path(path: []const u8): bool {
    return path.len >= 6 && std.mem.startsWith(u8, path, "/$bun/");
}

pub fn loader_by_name_simple(path: []const u8): LoaderId {
    if (std.mem.endsWith(u8, path, ".ts")) return 3;
    if (std.mem.endsWith(u8, path, ".tsx")) return 4;
    if (std.mem.endsWith(u8, path, ".js")) return 2;
    if (std.mem.endsWith(u8, path, ".json")) return 7;
    return 6;
}

pub struct RuntimeHost {
    allocator: std.mem.Allocator,
    disk: *const Disk,
    runtime_modules: *const RuntimeModules,
    builtin_names: *const BuiltinNames,
    platform: Platforms,
    replaced_builtins: []const u32,
    unlocked_builtins: []const u32,
    messages: *LoadMessages,
    unreadable: std.array_list.Managed(std.array_list.Managed(u8)),
    manifest: *const Manifest,
    reach: ReachWhileLoading?,
    reads_types: bool,

    ~init() {
        for (*item of _.unreadable.items) item.deinit();
        _.unreadable.deinit();
    }

    fn record_unreadable(*_, path: []const u8): []const u8 {
        let buf = std.array_list.Managed(u8).init(_.allocator);
        buf.appendSlice(path) catch { buf.deinit(); return ""; };
        _.unreadable.append(buf) catch buf.deinit();
        return "";
    }

    fn resolve_module(specifier: []const u8, importer: []const u8): HostResolution {
        const res = _.runtime_modules.resolve_module(specifier, importer) ?? return .Unclaimed;
        switch (res) {
            .Module id => return _.runtime_modules.module_resolution(id),
            .HostValue => return HostResolution{ HostValue: specifier },
        }
    }

    fn source_kind(*_, path: []const u8): SourceKind {
        if (kind := _.runtime_modules.file_kind(path)) {
            switch (kind) {
                .Module mod_id => return SourceKind{ RuntimeModule: mod_id },
                .Functions => return .RuntimeFunctions,
                .Declarations => return .TypesOnly,
                .Configuration => {},
            }
        }
        let msg = std.array_list.Managed(u8).init(_.allocator);
        defer msg.deinit();
        msg.appendSlice(path) catch return .TypesOnly;
        msg.appendSlice(" was loaded as code") catch return .TypesOnly;
        _.messages.report_internal_error(msg.items) catch {};
        return .TypesOnly;
    }

    fn take_unreadable(*_): std.array_list.Managed(std.array_list.Managed(u8)) {
        const out = _.unreadable;
        _.unreadable = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
        return out;
    }

    fn read(path: []const u8): ([]const u8)? {
        return if (is_host_path(path)) _.runtime_modules.read(path) else _.disk.read(path);
    }

    fn read_source(*_, path: []const u8): []const u8 {
        if (!is_host_path(path)) return _.disk.read_source(path);
        return _.runtime_modules.read(path) ?? _.record_unreadable(path);
    }

    fn is_seen_in_part(path: []const u8): bool {
        return is_host_path(path) && _.runtime_modules.is_seen_in_part(path);
    }

    fn read_part_seen_by_every_file(*_, path: []const u8): []const u8 {
        return _.runtime_modules.read_part_seen_by_every_file(path) ?? _.record_unreadable(path);
    }

    fn is_seen_by_every_file(path: []const u8, position: u32): bool {
        return _.runtime_modules.is_seen_by_every_file(path, position);
    }

    fn is_file(path: []const u8): bool {
        return if (is_host_path(path)) _.runtime_modules.file_kind(path) != null else _.disk.is_file(path);
    }

    fn is_dir(path: []const u8): bool {
        return if (is_host_path(path)) _.runtime_modules.is_directory(path) else _.disk.is_dir(path);
    }

    fn entries(path: []const u8): DirEntries {
        if (is_host_path(path)) return _.runtime_modules.entries(_.allocator, path) ?? DirEntries.init(_.allocator);
        return _.disk.entries(_.allocator, path);
    }

    fn script_kind(path: []const u8): ScriptKind? { * = path; return null; }

    fn resolve_code(request: *const CodeRequest): HostResolution {
        switch (request.kind) {
            .EntryPoint => return .Unclaimed,
            .Import, .Require => return _.resolve_module(request.specifier, request.importer),
        }
    }

    fn resolve_runtime_module(specifier: []const u8): HostResolution {
        return _.resolve_module(specifier, "");
    }

    fn hoists_top_level_variables(path: []const u8): bool {
        if (kind := _.runtime_modules.file_kind(path)) {
            switch (kind) { .Module => return true, else => return false }
        }
        return false;
    }

    fn is_library_file(path: []const u8): bool {
        if (kind := _.runtime_modules.file_kind(path)) {
            switch (kind) { .Functions => return true, else => return false }
        }
        return false;
    }

    fn is_seen_only_by_name(path: []const u8): bool {
        return !_.reads_types || _.runtime_modules.is_seen_only_by_name(path);
    }

    fn parse_code(*_, request: *const CodeParseRequest, text: []const u8): ParsedCode {
        * = text;
        const path = request.path;
        const compile_options = CompileParseOptions{
            path: path, script_kind: null,
            experimental_decorators: request.options.experimental_decorators,
            every_file_is_a_module: request.options.module_detection == MODULE_DETECTION_FORCE,
            jsdoc: request.jsdoc, accepts_legacy_octal: false, ignores_pure_comments: false,
        };
        * = compile_options;
        const source = ParsedSource.init(_.source_kind(path), loader_by_name_simple(path));
        return ParsedCode{ hir_id: 0, host_values: [], source: source };
    }

    fn finish_file(request: *const FinishedFile, source: *ParsedSource): std.array_list.Managed(HostResolution) {
        * = request;
        const lang_members: LanguageMembers = if (_.reach != null) .AskedOfText else .Held;
        const input = BuiltinUseInput{
            names: _.builtin_names, platform: _.platform, replaced: _.replaced_builtins,
            runs_tests: false, language_members: lang_members,
        };
        * = input;
        if (_.unlocked_builtins.len > 0) source.unlock(_.unlocked_builtins);
        return std.array_list.Managed(HostResolution).init(_.allocator);
    }

    fn follows_imports_on_request(): bool { return _.reach != null; }

    fn choose_imports_to_follow(files: []const ParsedFile): std.array_list.Managed(ImportFollowEntry)! {
        if (reach := _.reach) {
            const input = LoadInput{
                runtime_modules: _.runtime_modules, manifest: _.manifest,
                names: _.builtin_names, platform: _.platform,
            };
            return reach.choose_imports(_.allocator, &input, files);
        }
        return std.array_list.Managed(ImportFollowEntry).init(_.allocator);
    }
}
