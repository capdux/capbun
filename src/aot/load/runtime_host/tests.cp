// Source: bun-v1.5.0 src/aot/load/runtime_host/tests.rs | Eco: decouple

pub const FS_SOURCE: []const u8 = "/$bun/js/node/fs.ts";
pub const PATH_SOURCE: []const u8 = "/$bun/js/node/path.ts";
pub const OS_SOURCE: []const u8 = "/$bun/js/node/os.ts";
pub const VALIDATORS_SOURCE: []const u8 = "/$bun/js/internal/validators.ts";
pub const CONFIGURATION: []const u8 = "/$bun/js/tsconfig.json";
pub const MISSING_SOURCE: []const u8 = "/$bun/js/node/missing.ts";
pub const LIBRARY: []const u8 = "/bundled:///libs/lib.es5.d.ts";
pub const PROGRAM_FILE: []const u8 = "/project/src/a.ts";
pub const PROGRAM_TEXT: []const u8 = "export {};";
pub const MISSING_PROGRAM_FILE: []const u8 = "/project/src/missing.ts";
pub const HOST_VALUE_MODULE: []const u8 = "bun:only-the-host-has-it";
pub const STARTUP_FUNCTION_FILE: []const u8 = "/$bun/js/runtime/startup.ts";
pub const PRELUDE_FILE: []const u8 = "/$bun/js/runtime/prelude.ts";
pub const BUILTINS_DECL: []const u8 = "/$bun/js/types/builtins.d.ts";
pub const PRIVATE_DECL: []const u8 = "/$bun/js/types/private.d.ts";

pub enum RuntimeModule: u16 {
    NodeFs = 1,
    NodePath = 2,
    InternalValidators = 3,
    BunJsc = 4,
}

pub enum CodeImportKind: u8 {
    Import,
    Require,
    EntryPoint,
}

pub enum ExternalKind: u8 {
    HostValue,
    UncompiledCode,
}

pub enum FileKind: u8 {
    CodeTs,
    Declaration,
}

pub enum SourceKind: u8 {
    RuntimeModule,
    RuntimeFunctions,
    TypesOnly,
    Program,
}

pub enum LoaderKind: u8 {
    ByName,
    Ts,
}

pub struct ModuleSourceRes {
    module: RuntimeModule,
    path: []const u8,
}

pub struct ExternalRes {
    specifier: []const u8,
    kind: ExternalKind,
}

pub union(enum) HostResolution {
    Unclaimed: void,
    Module: RuntimeModule,
    ModuleSource: ModuleSourceRes,
    External: ExternalRes,
}

pub struct ParsedCode {
    file_kind: FileKind,
    source_kind: SourceKind,
    loader: LoaderKind,
    source_len: usize,
    has_errors: bool,
    has_plugin: bool,
    has_wasm: bool,
}

pub struct RuntimeHost {
    allocator: std.mem.Allocator,
    messages: std.array_list.Managed([]const u8),
    unreadable_host: std.array_list.Managed([]const u8),
    unreadable_disk: std.array_list.Managed([]const u8),

    static fn init(allocator: std.mem.Allocator): RuntimeHost {
        return RuntimeHost{
            allocator: allocator,
            messages: std.array_list.Managed([]const u8).init(allocator),
            unreadable_host: std.array_list.Managed([]const u8).init(allocator),
            unreadable_disk: std.array_list.Managed([]const u8).init(allocator),
        };
    }

    ~init() {
        _.messages.deinit();
        _.unreadable_host.deinit();
        _.unreadable_disk.deinit();
    }

    fn isArchivePath(path: []const u8): bool {
        return std.mem.startsWith(u8, path, "/$bun/");
    }

    fn isFile(path: []const u8): bool {
        if (std.mem.eql(u8, path, FS_SOURCE)) return true;
        if (std.mem.eql(u8, path, PATH_SOURCE)) return true;
        if (std.mem.eql(u8, path, OS_SOURCE)) return true;
        if (std.mem.eql(u8, path, VALIDATORS_SOURCE)) return true;
        if (std.mem.eql(u8, path, CONFIGURATION)) return true;
        if (std.mem.eql(u8, path, LIBRARY)) return true;
        if (std.mem.eql(u8, path, PROGRAM_FILE)) return true;
        if (std.mem.eql(u8, path, STARTUP_FUNCTION_FILE)) return true;
        if (std.mem.eql(u8, path, PRELUDE_FILE)) return true;
        if (std.mem.eql(u8, path, BUILTINS_DECL)) return true;
        if (std.mem.eql(u8, path, PRIVATE_DECL)) return true;
        return false;
    }

    fn isDir(path: []const u8): bool {
        if (std.mem.eql(u8, path, "/$bun/js")) return true;
        if (std.mem.eql(u8, path, "/$bun/js/node")) return true;
        if (std.mem.eql(u8, path, "/project/src")) return true;
        return false;
    }

    fn realpath(path: []const u8): []const u8 {
        return path;
    }

    fn read(path: []const u8): ([]const u8)? {
        if (std.mem.eql(u8, path, FS_SOURCE)) return "export function readFileSync() {}";
        if (std.mem.eql(u8, path, PATH_SOURCE)) return "export function join() {}";
        if (std.mem.eql(u8, path, CONFIGURATION)) return "{\"compilerOptions\":{}}";
        if (std.mem.eql(u8, path, LIBRARY)) return "interface Object {}";
        if (std.mem.eql(u8, path, PROGRAM_FILE)) return PROGRAM_TEXT;
        if (std.mem.eql(u8, path, STARTUP_FUNCTION_FILE)) return "export function startup() {}";
        if (std.mem.eql(u8, path, PRELUDE_FILE)) return "export function prelude() {}";
        if (std.mem.eql(u8, path, BUILTINS_DECL)) return "declare var Bun: any;";
        if (std.mem.eql(u8, path, PRIVATE_DECL)) return "declare var $internal: any;";
        return null;
    }

    fn readSource(*_, path: []const u8): []const u8! {
        if (text := _.read(path)) return text;
        if (_.isArchivePath(path)) {
            _.unreadable_host.append(path)?;
        } else {
            _.unreadable_disk.append(path)?;
        }
        return "";
    }

    fn resolveCode(specifier: []const u8, importer: []const u8, kind: CodeImportKind): HostResolution {
        if (kind == .EntryPoint) return HostResolution{ .Unclaimed = {} };
        if (std.mem.eql(u8, specifier, "fs") || std.mem.eql(u8, specifier, "node:fs")) {
            return HostResolution{ .ModuleSource = ModuleSourceRes{ module: .NodeFs, path: FS_SOURCE } };
        }
        if (std.mem.eql(u8, specifier, "node:path")) {
            return HostResolution{ .ModuleSource = ModuleSourceRes{ module: .NodePath, path: PATH_SOURCE } };
        }
        if (std.mem.eql(u8, specifier, "bun:jsc")) {
            return HostResolution{ .Module = .BunJsc };
        }
        if (std.mem.eql(u8, specifier, HOST_VALUE_MODULE)) {
            return HostResolution{ .External = ExternalRes{ specifier: HOST_VALUE_MODULE, kind: .HostValue } };
        }
        if (_.isArchivePath(importer)) {
            if (std.mem.eql(u8, specifier, "internal/validators") ||
                std.mem.eql(u8, specifier, "../internal/validators"))
            {
                return HostResolution{
                    .ModuleSource = ModuleSourceRes{ module: .InternalValidators, path: VALIDATORS_SOURCE },
                };
            }
            if (std.mem.eql(u8, specifier, "./path")) {
                return HostResolution{
                    .ModuleSource = ModuleSourceRes{ module: .NodePath, path: PATH_SOURCE },
                };
            }
        }
        return HostResolution{ .Unclaimed = {} };
    }

    fn resolveRuntimeModule(specifier: []const u8): HostResolution {
        return _.resolveCode(specifier, "", .Import);
    }

    fn isLibraryFile(path: []const u8): bool {
        return std.mem.eql(u8, path, STARTUP_FUNCTION_FILE) || std.mem.eql(u8, path, PRELUDE_FILE);
    }

    fn hoistsTopLevelVariables(path: []const u8): bool {
        return std.mem.eql(u8, path, FS_SOURCE) || std.mem.eql(u8, path, PATH_SOURCE);
    }

    fn parseCode(*_, path: []const u8): ParsedCode! {
        if (std.mem.eql(u8, path, CONFIGURATION)) {
            _.messages.append("/$bun/js/tsconfig.json was loaded as code")?;
            return ParsedCode{
                file_kind: .Declaration,
                source_kind: .TypesOnly,
                loader: .Ts,
                source_len: 0,
                has_errors: false,
                has_plugin: false,
                has_wasm: false,
            };
        }
        if (std.mem.eql(u8, path, MISSING_SOURCE)) {
            _.messages.append("/$bun/js/node/missing.ts was loaded as code")?;
            return ParsedCode{
                file_kind: .Declaration,
                source_kind: .TypesOnly,
                loader: .Ts,
                source_len: 0,
                has_errors: false,
                has_plugin: false,
                has_wasm: false,
            };
        }
        const text = _.readSource(path)?;
        if (std.mem.eql(u8, path, BUILTINS_DECL) || std.mem.eql(u8, path, PRIVATE_DECL)) {
            return ParsedCode{
                file_kind: .Declaration,
                source_kind: .TypesOnly,
                loader: .Ts,
                source_len: text.len,
                has_errors: false,
                has_plugin: false,
                has_wasm: false,
            };
        }
        const sk: SourceKind = if (_.isLibraryFile(path)) .RuntimeFunctions else .RuntimeModule;
        return ParsedCode{
            file_kind: .CodeTs,
            source_kind: sk,
            loader: .Ts,
            source_len: text.len,
            has_errors: false,
            has_plugin: false,
            has_wasm: false,
        };
    }

    fn loaderOf(path: []const u8, type_attr: ([]const u8)?): LoaderKind {
        * = path;
        * = type_attr;
        return .ByName;
    }

    fn isPluginSource(path: []const u8): bool {
        * = path;
        return false;
    }
}

pub fn testArchiveFilesAndDirectories(allocator: std.mem.Allocator)! {
    let host = RuntimeHost.init(allocator);
    const fs_text = host.read(FS_SOURCE) ?? return error.MissingFs;
    std.testing.expect(fs_text.len > 0)?;
    std.testing.expect(host.isFile(FS_SOURCE))?;
    std.testing.expectEqualStrings(FS_SOURCE, host.realpath(FS_SOURCE))?;
    std.testing.expectEqualStrings(fs_text, host.readSource(FS_SOURCE)?)?;
    std.testing.expect(host.isFile(CONFIGURATION))?;
    std.testing.expect(host.read(CONFIGURATION) != null)?;
    std.testing.expectEqual(@as(usize, 0), host.unreadable_host.items.len)?;

    std.testing.expect(host.isDir("/$bun/js") && host.isDir("/$bun/js/node"))?;
    std.testing.expect(!host.isFile("/$bun/js/node"))?;
    std.testing.expect(!host.isDir(FS_SOURCE))?;
    std.testing.expect(!host.isDir("/$bun/plugin"))?;
}

pub fn testInternalAndRelativeResolution(allocator: std.mem.Allocator)! {
    let host = RuntimeHost.init(allocator);
    const internal = host.resolveCode("internal/validators", FS_SOURCE, .Import);
    switch (internal) {
        .ModuleSource => |ms| {
            std.testing.expectEqual(RuntimeModule.InternalValidators, ms.module)?;
            std.testing.expectEqualStrings(VALIDATORS_SOURCE, ms.path)?;
        },
        else => return error.ExpectedModuleSource,
    }
    std.testing.expectEqual(HostResolution{ .Unclaimed = {} }, host.resolveCode("internal/validators", PROGRAM_FILE, .Import))?;
    std.testing.expectEqual(HostResolution{ .Unclaimed = {} }, host.resolveRuntimeModule("internal/validators"))?;

    const rel_path = host.resolveCode("./path", FS_SOURCE, .Import);
    const node_path = host.resolveCode("node:path", FS_SOURCE, .Import);
    switch (rel_path) {
        .ModuleSource => |a| switch (node_path) {
            .ModuleSource => |b| std.testing.expectEqual(a.module, b.module)?,
            else => return error.ExpectedModuleSource,
        },
        else => return error.ExpectedModuleSource,
    }
    std.testing.expectEqual(HostResolution{ .Unclaimed = {} }, host.resolveCode("./nothing", FS_SOURCE, .Import))?;
    std.testing.expectEqual(HostResolution{ .Unclaimed = {} }, host.resolveCode("./path", PROGRAM_FILE, .Import))?;
}

pub fn testNativeHostValueAndEntryPoint(allocator: std.mem.Allocator)! {
    let host = RuntimeHost.init(allocator);
    const specs: [2][]const u8 = [ "fs", "node:fs" ];
    const importers: [2][]const u8 = [ FS_SOURCE, OS_SOURCE ];
    for (spec of specs) {
        for (importer of importers) {
            switch (host.resolveCode(spec, importer, .Import)) {
                .ModuleSource => |ms| std.testing.expectEqual(RuntimeModule.NodeFs, ms.module)?,
                else => return error.ExpectedNodeFs,
            }
            switch (host.resolveCode(spec, importer, .Require)) {
                .ModuleSource => |ms| std.testing.expectEqual(RuntimeModule.NodeFs, ms.module)?,
                else => return error.ExpectedNodeFs,
            }
        }
    }
    switch (host.resolveCode("bun:jsc", FS_SOURCE, .Import)) {
        .Module => |m| std.testing.expectEqual(RuntimeModule.BunJsc, m)?,
        else => return error.ExpectedBunJsc,
    }
    switch (host.resolveCode(HOST_VALUE_MODULE, FS_SOURCE, .Import)) {
        .External => |ext| std.testing.expectEqual(ExternalKind.HostValue, ext.kind)?,
        else => return error.ExpectedHostValue,
    }
    const entry_specs: [4][]const u8 = [ "node:fs", "bun:jsc", "bun:main", FS_SOURCE ];
    for (spec of entry_specs) {
        std.testing.expectEqual(HostResolution{ .Unclaimed = {} }, host.resolveCode(spec, "", .EntryPoint))?;
    }
}

pub fn testDiskLibraryParsingAndUnreadable(allocator: std.mem.Allocator)! {
    let host = RuntimeHost.init(allocator);
    std.testing.expect(host.isFile(LIBRARY))?;
    std.testing.expect(host.read(LIBRARY) != null)?;
    std.testing.expect(!host.isFile("/bundled:///libs/lib.missing.d.ts"))?;
    std.testing.expect(host.isFile(PROGRAM_FILE) && !host.isDir(PROGRAM_FILE))?;
    std.testing.expect(host.isDir("/project/src"))?;
    std.testing.expect(!host.isFile(MISSING_PROGRAM_FILE))?;

    const parsed_fs = host.parseCode(FS_SOURCE)?;
    std.testing.expectEqual(FileKind.CodeTs, parsed_fs.file_kind)?;
    std.testing.expectEqual(SourceKind.RuntimeModule, parsed_fs.source_kind)?;
    const parsed_startup = host.parseCode(STARTUP_FUNCTION_FILE)?;
    std.testing.expectEqual(SourceKind.RuntimeFunctions, parsed_startup.source_kind)?;
    const parsed_decl = host.parseCode(BUILTINS_DECL)?;
    std.testing.expectEqual(FileKind.Declaration, parsed_decl.file_kind)?;
    std.testing.expectEqual(SourceKind.TypesOnly, parsed_decl.source_kind)?;

    const parsed_cfg = host.parseCode(CONFIGURATION)?;
    std.testing.expectEqual(SourceKind.TypesOnly, parsed_cfg.source_kind)?;
    std.testing.expectEqual(@as(usize, 1), host.messages.items.len)?;
    std.testing.expect(std.mem.endsWith(u8, host.messages.items[0], "/$bun/js/tsconfig.json was loaded as code"))?;
    host.messages.clearRetainingCapacity();

    const parsed_missing = host.parseCode(MISSING_SOURCE)?;
    std.testing.expectEqual(SourceKind.TypesOnly, parsed_missing.source_kind)?;
    std.testing.expectEqual(@as(usize, 1), host.messages.items.len)?;
    std.testing.expect(std.mem.endsWith(u8, host.messages.items[0], "/$bun/js/node/missing.ts was loaded as code"))?;
    host.messages.clearRetainingCapacity();

    std.testing.expectEqual(@as(usize, 0), (host.readSource(MISSING_PROGRAM_FILE)?).len)?;
    std.testing.expectEqual(@as(usize, 0), (host.readSource(MISSING_SOURCE)?).len)?;
    std.testing.expectEqual(@as(usize, 0), (host.readSource("/$bun/plugin/v/config")?).len)?;
    std.testing.expectEqual(@as(usize, 2), host.unreadable_host.items.len)?;
    std.testing.expectEqual(@as(usize, 1), host.unreadable_disk.items.len)?;

    std.testing.expect(host.isLibraryFile(STARTUP_FUNCTION_FILE) && !host.hoistsTopLevelVariables(STARTUP_FUNCTION_FILE))?;
    std.testing.expect(!host.isLibraryFile(FS_SOURCE) && host.hoistsTopLevelVariables(FS_SOURCE))?;
    std.testing.expect(!host.isLibraryFile(PROGRAM_FILE) && !host.hoistsTopLevelVariables(PROGRAM_FILE))?;
    std.testing.expectEqual(LoaderKind.ByName, host.loaderOf(FS_SOURCE, null))?;
    std.testing.expectEqual(LoaderKind.ByName, host.loaderOf(FS_SOURCE, "json"))?;
    std.testing.expect(!host.isPluginSource(FS_SOURCE))?;
}
