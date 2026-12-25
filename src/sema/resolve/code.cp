// Source: bun-v1.5.0 src/sema/resolve/code.rs | Eco: standalone
//! Code module resolution types, request descriptors, failure kinds, and resolver code state.

pub type HostModuleId = u32;

pub enum DeclaredModuleType: u8 { Unknown, CommonJs, Module }
pub enum MemoKind: u8 { Unshared, Sharded }
pub enum ScriptKind: u8 { Js, Jsx, Ts, Tsx, Json, Dts }

pub enum ImportSiteKind: u8 {
    ImportDecl, ExportNamed, ExportStar, ImportEquals, ImportCall, ImportByTestRunner,
    Require, RequireResolve, ImportMetaRequire, ImportMetaResolve,
    GetBuiltinModule, RequireByTestRunner, MockModule,
}

pub enum CodeImportKind: u8 {
    EntryPoint, Import, Require,

    static fn from_site(kind: ImportSiteKind): CodeImportKind {
        return switch (kind) {
            .ImportEquals, .Require, .RequireResolve, .ImportMetaRequire,
            .GetBuiltinModule, .RequireByTestRunner => .Require,
            else => .Import,
        };
    }
}

pub enum CodeImportForm: u8 {
    Static, Dynamic, ResolveOnly, Macro, WrittenByHost, Guess,

    static fn from_site(kind: ImportSiteKind): CodeImportForm {
        return switch (kind) {
            .ImportCall, .ImportByTestRunner => .Dynamic,
            .RequireResolve, .ImportMetaResolve, .MockModule => .ResolveOnly,
            else => .Static,
        };
    }
}

pub struct AttributeEntry { key: []const u8, val: []const u8 }

pub struct CodeRequest {
    specifier: []const u8,
    importer: []const u8,
    directory: []const u8,
    kind: CodeImportKind,
    form: CodeImportForm,
    /// The keys and values of `with { ... }`.
    attributes: []const AttributeEntry = [],
}

pub struct SiteOfComputedLoad {
    folder: []const u8 = "",
    type_attribute: ([]const u8)? = null,
    opens_database: bool = false,
    starts_at_own_folder: bool = false,
    is_written_in_load: bool = false,
}

pub struct ComputedCodeRequest {
    prefix: []const u8,
    suffix: []const u8,
    importer: []const u8,
    directory: []const u8,
    kind: CodeImportKind,
    form: CodeImportForm,
    site: SiteOfComputedLoad = SiteOfComputedLoad{},
}

pub enum CodeFailure: u8 {
    ModuleNotFound,
    PackageNotFound,
    BuiltinModuleNotFound,
    PackagePathNotExported,
    PackageImportNotDefined,
    InvalidModuleSpecifier,
    InvalidPackageTarget,
    InvalidPackageConfiguration,
    UnsupportedDirectoryImport,
    QueryString,

    fn is_refusal_of_package_json(): bool {
        return switch (_) {
            .PackagePathNotExported, .PackageImportNotDefined, .InvalidModuleSpecifier,
            .InvalidPackageTarget, .InvalidPackageConfiguration, .UnsupportedDirectoryImport => true,
            .ModuleNotFound, .PackageNotFound, .BuiltinModuleNotFound, .QueryString => false,
        };
    }
}

pub enum ExternalKind: u8 { UncompiledCode, HostValue }
pub struct CodeFile { path: []const u8, host_module: HostModuleId? = null, required: ([]const u8)? = null }
pub struct ExternalResolution { specifier: []const u8, kind: ExternalKind }
pub union(enum) CodeResolution { File: CodeFile, HostModule: HostModuleId, External: ExternalResolution, Erased, NotFound: CodeFailure }
pub enum ComputedUnknown: u8 { NoPattern, NoConstantPrefix, PackageImports, ConfigPaths, ExternalCandidate }
pub union(enum) ComputedCandidate { File: CodeFile, HostModule: HostModuleId }
pub struct ComputedSpelling { text: []const u8, candidate: u32 }
pub struct ComputedCandidates { candidates: []const ComputedCandidate, spellings: []const ComputedSpelling }
pub struct ComputedAll { cause: ComputedUnknown, host_modules: []const ComputedCandidate }
pub union(enum) ComputedResolution { Candidates: ComputedCandidates, All: ComputedAll }
pub union(enum) SiteResolution { Constant: CodeResolution, Computed: ComputedResolution }

pub struct PathSet {
    ptr: ([*][]const u8)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn contains(path: []const u8): bool {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            const item = unsafe { _.ptr.?[i] };
            if (std.mem.eql(u8, item, path)) return true;
        }
        return false;
    }

    fn insert(*_, path: []const u8) {
        if (_.contains(path)) return;
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.cap_val == 0)
                    std.heap.c_allocator.alloc([]const u8, new_cap) catch @panic("OOM")
                else
                    std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = path; }
        _.len_val += 1;
    }

    fn items(): []const []const u8 {
        if (_.len_val == 0) return [];
        return unsafe { _.ptr.?[0.._.len_val] };
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { std.heap.c_allocator.free(_.ptr.?[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct ManifestTextEntry {
    path: []const u8,
    text: ([]const u8)?,
}

pub struct ManifestTextCache {
    ptr: ([*]ManifestTextEntry)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn get(path: []const u8): ManifestTextEntry? {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            const entry = unsafe { _.ptr.?[i] };
            if (std.mem.eql(u8, entry.path, path)) return entry;
        }
        return null;
    }

    fn insert(*_, path: []const u8, text: ([]const u8)?): ([]const u8)? {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.cap_val == 0)
                    std.heap.c_allocator.alloc(ManifestTextEntry, new_cap) catch @panic("OOM")
                else
                    std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = ManifestTextEntry{ path: path, text: text }; }
        _.len_val += 1;
        return text;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { std.heap.c_allocator.free(_.ptr.?[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct CodeHost {
    ctx: *!? = null,
    read_fn: *const fn (*!?, []const u8) ([]const u8)?,
    keep_fn: *const fn (*!?, []const u8) []const u8,

    fn read(path: []const u8): ([]const u8)? { return _.read_fn(_.ctx, path); }
    fn keep(bytes: []const u8): []const u8 { return _.keep_fn(_.ctx, bytes); }
}

pub struct CodeOptions {
    flags: u32 = 0,
}

pub struct ConfigCaches {
    kind: MemoKind = .Sharded,
}

pub struct CodeState {
    host: CodeHost,
    options: CodeOptions,
    required_files: PathSet = PathSet{},
    files_found_with_side_effects: PathSet = PathSet{},
    configs: ConfigCaches = ConfigCaches{},
    manifest_texts: ManifestTextCache = ManifestTextCache{},
    caches_manifest_texts: bool = true,

    static fn for_compile(host: CodeHost, options: CodeOptions): CodeState {
        return CodeState{
            host: host,
            options: options,
            configs: ConfigCaches{ kind: .Sharded },
            caches_manifest_texts: true,
        };
    }

    fn files_required_in_place_of_others(): []const []const u8 {
        return _.required_files.items();
    }

    fn is_found_with_side_effects(path: []const u8): bool {
        return _.files_found_with_side_effects.contains(path);
    }

    fn code_options(): CodeOptions { return _.options; }
    fn code_host(): CodeHost { return _.host; }
    fn config_caches(): ConfigCaches { return _.configs; }

    fn read_manifest_text(*_, path: []const u8): ([]const u8)? {
        if (!_.caches_manifest_texts) return _.host.read(path);
        if (known := _.manifest_texts.get(path)) return known.text;
        const raw = _.host.read(path);
        const kept: ([]const u8)? = if (txt := raw) _.host.keep(txt) else null;
        return _.manifest_texts.insert(_.host.keep(path), kept);
    }
}

pub fn script_kind_from_file_name(path: []const u8): ScriptKind? {
    if (std.mem.endsWith(u8, path, ".d.ts") || std.mem.endsWith(u8, path, ".d.mts") || std.mem.endsWith(u8, path, ".d.cts")) {
        return .Dts;
    }
    if (std.mem.endsWith(u8, path, ".ts") || std.mem.endsWith(u8, path, ".mts") || std.mem.endsWith(u8, path, ".cts")) {
        return .Ts;
    }
    if (std.mem.endsWith(u8, path, ".tsx")) return .Tsx;
    if (std.mem.endsWith(u8, path, ".jsx")) return .Jsx;
    if (std.mem.endsWith(u8, path, ".js") || std.mem.endsWith(u8, path, ".mjs") || std.mem.endsWith(u8, path, ".cjs")) {
        return .Js;
    }
    if (std.mem.endsWith(u8, path, ".json")) return .Json;
    return null;
}

pub fn is_typescript_file_name(path: []const u8): bool {
    if (kind := script_kind_from_file_name(path)) {
        return kind == .Ts || kind == .Tsx;
    }
    return false;
}

pub struct JsonField {
    key: []const u8,
    val_index: u32,
}

pub union(enum) JsonNode {
    Null,
    Bool: bool,
    Num: f64,
    Str: []const u8,
    Object: []const JsonField,
}

pub fn get_first(node: JsonNode, key: []const u8): u32? {
    return switch (node) {
        .Object entries => {
            for (entry of entries) {
                if (std.mem.eql(u8, entry.key, key)) return entry.val_index;
            }
            return null;
        },
        else => null,
    };
}
