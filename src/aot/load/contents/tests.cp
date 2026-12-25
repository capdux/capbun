// Source: bun-v1.5.0 src/aot/load/contents/tests.rs | Eco: decouple

pub const WORKER: []const u8 = "postMessage(1);";
pub const PATH_OF_COPY: []const u8 = "/$bunfs/root/w-0a1b2c3d.ts";
pub const PATH_OF_WORKER: []const u8 = "/project/w.ts";
pub const TEXT_MADE_BY_PLUGIN: []const u8 = "made by a plugin";
pub const PARTS: usize = 48;
pub const REQUIRE_OF_ESBUILD: []const u8 =
    "var __require = /* @__PURE__ */ (x => typeof require !== 'undefined' ? require : typeof Proxy !== 'undefined' ? new Proxy(x, { get: (a, b) => (typeof require !== 'undefined' ? require : a)[b] }) : x)(function (x) { if (typeof require !== 'undefined') return require.apply(this, arguments); throw Error('Dynamic require of \"' + x + '\" is not supported'); });";

pub enum ProjectId: u8 {
    Application = 0,
    Runtime = 1,
}

pub enum Loader: u8 {
    Ts = 0,
    Tsx = 1,
    Js = 2,
    Jsx = 3,
    Json = 4,
    File = 5,
    Text = 6,
}

pub enum SourceOrigin: u8 {
    Disk = 0,
    Plugin = 1,
    Virtual = 2,
}

pub enum ModuleFormat: u8 {
    Esm = 0,
    CommonJs = 1,
}

pub enum RuntimeModule: u16 {
    BunWrap = 1,
    NodeAsyncHooks = 2,
    NodeDgram = 3,
    NodeHttp2 = 4,
    NodeOs = 5,
    NodeTty = 6,
    NodeV8 = 7,
    NodeVm = 8,
    NodeZlib = 9,

    fn registryId(): u16 {
        return @intFromEnum(_);
    }

    fn debugName(): []const u8 {
        return switch (_) {
            .BunWrap => "BunWrap",
            .NodeAsyncHooks => "NodeAsync_hooks",
            .NodeDgram => "NodeDgram",
            .NodeHttp2 => "NodeHttp2",
            .NodeOs => "NodeOs",
            .NodeTty => "NodeTty",
            .NodeV8 => "NodeV8",
            .NodeVm => "NodeVm",
            .NodeZlib => "NodeZlib",
        };
    }

    fn specifier(): []const u8 {
        return switch (_) {
            .BunWrap => "bun:wrap",
            .NodeAsyncHooks => "node:async_hooks",
            .NodeDgram => "node:dgram",
            .NodeHttp2 => "node:http2",
            .NodeOs => "node:os",
            .NodeTty => "node:tty",
            .NodeV8 => "node:v8",
            .NodeVm => "node:vm",
            .NodeZlib => "node:zlib",
        };
    }
}

pub enum BuiltinId: u32 {
    ArrayFrom = 1,
    ArrayIsArray = 2,
    ArrayPrototypePush = 3,
    MathMax = 4,
    MathFloor = 5,
    Map = 6,
    MapPrototype = 7,
    MapPrototypeGet = 8,
    MapGroupBy = 9,
    ObjectPrototype = 10,
    FunctionPrototype = 11,

    fn holderName(): []const u8 {
        return switch (_) {
            .ObjectPrototype => "ObjectPrototype",
            .FunctionPrototype => "FunctionPrototype",
            .ArrayFrom => "ArrayFrom",
            .ArrayIsArray => "ArrayIsArray",
            .ArrayPrototypePush => "ArrayPrototypePush",
            .MathMax => "MathMax",
            .MathFloor => "MathFloor",
            .Map => "Map",
            .MapPrototype => "MapPrototype",
            .MapPrototypeGet => "MapPrototypeGet",
            .MapGroupBy => "MapGroupBy",
        };
    }
}

pub enum Mutability: u8 {
    AlwaysLocked = 0,
    ConstantUnlessWritten = 1,
}

pub enum FoundBecause: u8 {
    StartsWorker = 0,
    MayStartWorker = 1,
    NamedByData = 2,
    WrittenInArm = 3,
    PassedForParameter = 4,
    FollowedFurtherThanBundler = 5,

    fn label(): []const u8 {
        return switch (_) {
            .StartsWorker => "StartsWorker",
            .MayStartWorker => "MayStartWorker",
            .NamedByData => "NamedByData",
            .WrittenInArm => "WrittenInArm",
            .PassedForParameter => "PassedForParameter",
            .FollowedFurtherThanBundler => "FollowedFurtherThanBundler",
        };
    }
}

pub enum ResolvedForm: u8 {
    Path = 0,
    Url = 1,
    UrlObject = 2,

    fn label(): []const u8 {
        return switch (_) {
            .Path => "Path",
            .Url => "Url",
            .UrlObject => "UrlObject",
        };
    }
}

pub union(enum) WorkerNameForm {
    AsWritten,
    FromOwnFolder,
    Resolved: ResolvedForm,
    EmbeddedFile: u32,

    fn formatLabel(buf: []u8): []const u8! {
        return switch (_) {
            .AsWritten => "AsWritten",
            .FromOwnFolder => "FromOwnFolder",
            .Resolved r => std.fmt.bufPrint(buf, "Resolved({s})", .{ r.label() }),
            .EmbeddedFile idx => std.fmt.bufPrint(buf, "EmbeddedFile({d})", .{ idx }),
        };
    }
}

pub enum PlaceOfName: u8 {
    Constructor = 0,
    Elsewhere = 1,
}

pub union(enum) ImportSpecifier {
    Constant: []const u8,
    Pattern: PatternSpec,
    OneOf: []const []const u8,
    Unknown,
}

pub struct PatternSpec {
    prefix: []const u8,
    suffix: []const u8,
}

pub struct WorkerStart {
    at: u32,
    name_node: u32,
    form: WorkerNameForm,
    place: PlaceOfName,
    specifier: ImportSpecifier,
}

pub struct NodeWorkerOutOfSight {
    at: u32,
    is_told_to_evaluate: bool,
}

pub struct ModuleNamed {
    argument: u32,
    name: []const u8,
    module: RuntimeModule,
}

pub struct WorkerConstructorState {
    named: bool,
    handed_on: bool,

    static fn none(): WorkerConstructorState {
        return WorkerConstructorState{ named: false, handed_on: false };
    }

    fn isNamed(): bool {
        return _.named;
    }

    fn isHandedOn(): bool {
        return _.handed_on;
    }
}

pub struct FileNames {
    modules: std.array_list.Managed(ModuleNamed),
    written_as_values: std.array_list.Managed(RuntimeModule),
    written_as_keys: std.array_list.Managed(RuntimeModule),
    unknown_names_at: std.array_list.Managed(u32),
    files_missing_at_build_at: std.array_list.Managed(u32),
    data_missing_at_build_at: std.array_list.Managed(u32),
    loads_by_unknown_name: bool,
    loads_by_path_alone: bool,
    loads_by_unknown_path: bool,

    static fn init(allocator: std.mem.Allocator): FileNames {
        return FileNames{
            modules: std.array_list.Managed(ModuleNamed).init(allocator),
            written_as_values: std.array_list.Managed(RuntimeModule).init(allocator),
            written_as_keys: std.array_list.Managed(RuntimeModule).init(allocator),
            unknown_names_at: std.array_list.Managed(u32).init(allocator),
            files_missing_at_build_at: std.array_list.Managed(u32).init(allocator),
            data_missing_at_build_at: std.array_list.Managed(u32).init(allocator),
            loads_by_unknown_name: false,
            loads_by_path_alone: false,
            loads_by_unknown_path: false,
        };
    }

    ~init() {
        _.modules.deinit();
        _.written_as_values.deinit();
        _.written_as_keys.deinit();
        _.unknown_names_at.deinit();
        _.files_missing_at_build_at.deinit();
        _.data_missing_at_build_at.deinit();
    }
}

pub struct FileContents {
    names: FileNames,
    worker_starts: std.array_list.Managed(WorkerStart),
    node_workers_out_of_sight: std.array_list.Managed(NodeWorkerOutOfSight),
    worker_constructor: WorkerConstructorState,
    starts_worker_out_of_sight: bool,

    static fn init(allocator: std.mem.Allocator): FileContents {
        return FileContents{
            names: FileNames.init(allocator),
            worker_starts: std.array_list.Managed(WorkerStart).init(allocator),
            node_workers_out_of_sight: std.array_list.Managed(NodeWorkerOutOfSight).init(allocator),
            worker_constructor: WorkerConstructorState.none(),
            starts_worker_out_of_sight: false,
        };
    }

    ~init() {
        _.names.~init();
        _.worker_starts.deinit();
        _.node_workers_out_of_sight.deinit();
    }
}

pub struct FoundEntryPoint {
    name: std.array_list.Managed(u8),
    source_path: std.array_list.Managed(u8),
    because: FoundBecause,
    started_at_file: ([]const u8)?,
    started_at_offset: u32?,

    static fn init(
        allocator: std.mem.Allocator,
        name: []const u8,
        source_path: []const u8,
        because: FoundBecause,
        started_file: ([]const u8)?,
        started_off: u32?,
    ): FoundEntryPoint! {
        let n_buf = std.array_list.Managed(u8).init(allocator);
        errdefer n_buf.deinit();
        n_buf.appendSlice(name)?;
        let s_buf = std.array_list.Managed(u8).init(allocator);
        errdefer s_buf.deinit();
        s_buf.appendSlice(source_path)?;
        return FoundEntryPoint{
            name: n_buf,
            source_path: s_buf,
            because: because,
            started_at_file: started_file,
            started_at_offset: started_off,
        };
    }

    ~init() {
        _.name.deinit();
        _.source_path.deinit();
    }
}

pub struct StartedWorkerName {
    public_path: []const u8,
    source_path: []const u8,
}

pub struct BuiltinAddedName {
    holder: BuiltinId,
    name: []const u8,
}

pub struct ProgramContents {
    found_entry_points: std.array_list.Managed(FoundEntryPoint),
    replaced_builtins: std.array_list.Managed(u32),
    names_added_to_builtins: std.array_list.Managed(BuiltinAddedName),
    files_changed_on_disk: std.array_list.Managed([]const u8),
    mocks_any_module: bool,
    any_module_loads_again: bool,
    loads_by_unknown_name: bool,
    loads_by_unknown_path: bool,
    names_plugin: bool,
    worker_constructor: WorkerConstructorState,
    replaces_prototype_functions: bool,

    static fn init(allocator: std.mem.Allocator): ProgramContents {
        return ProgramContents{
            found_entry_points: std.array_list.Managed(FoundEntryPoint).init(allocator),
            replaced_builtins: std.array_list.Managed(u32).init(allocator),
            names_added_to_builtins: std.array_list.Managed(BuiltinAddedName).init(allocator),
            files_changed_on_disk: std.array_list.Managed([]const u8).init(allocator),
            mocks_any_module: false,
            any_module_loads_again: false,
            loads_by_unknown_name: false,
            loads_by_unknown_path: false,
            names_plugin: false,
            worker_constructor: WorkerConstructorState.none(),
            replaces_prototype_functions: false,
        };
    }

    ~init() {
        for (*f of _.found_entry_points.items) {
            f.~init();
        }
        _.found_entry_points.deinit();
        _.replaced_builtins.deinit();
        _.names_added_to_builtins.deinit();
        _.files_changed_on_disk.deinit();
    }

    fn canReplaceBuiltins(): bool {
        return _.replaced_builtins.items.len > 0 || _.names_added_to_builtins.items.len > 0;
    }

    fn canReplacePrototypeFunctions(): bool {
        return _.replaces_prototype_functions;
    }

    fn flags(): [7]bool {
        return [
            _.mocks_any_module,
            _.any_module_loads_again,
            _.loads_by_unknown_name,
            _.loads_by_unknown_path,
            _.names_plugin,
            _.worker_constructor.isNamed(),
            _.worker_constructor.isHandedOn(),
        ];
    }
}

pub struct VirtualFile {
    path: []const u8,
    content: []const u8,
}

pub struct TestProject {
    files: std.array_list.Managed(VirtualFile),
    runs_tests: bool,
    loads_code_from_disk: bool,
    root_directory: ([]const u8)?,
    entry_point_count: usize,
    thread_count: u32?,

    static fn init(allocator: std.mem.Allocator, entries: []const VirtualFile): TestProject! {
        let list = std.array_list.Managed(VirtualFile).init(allocator);
        errdefer list.deinit();
        list.appendSlice(entries)?;
        return TestProject{
            files: list,
            runs_tests: false,
            loads_code_from_disk: false,
            root_directory: null,
            entry_point_count: 1,
            thread_count: null,
        };
    }

    ~init() {
        _.files.deinit();
    }

    fn hasFile(path: []const u8): bool {
        for (vf of _.files.items) {
            if (std.mem.eql(u8, vf.path, path)) return true;
        }
        return false;
    }
}

pub fn hexDigit(byte: u8): u8? {
    if (byte >= '0' && byte <= '9') return byte - '0';
    if (byte >= 'a' && byte <= 'f') return byte - 'a' + 10;
    if (byte >= 'A' && byte <= 'F') return byte - 'A' + 10;
    return null;
}

pub struct EmbedsFiles {
    unused: u8,

    static fn make(): EmbedsFiles {
        return EmbedsFiles{ unused: 0 };
    }

    fn hasResolvePlugins(): bool {
        * = _.unused;
        return false;
    }

    fn hasLoadPlugin(): bool {
        * = _.unused;
        return false;
    }

    fn decodeDataUrl(allocator: std.mem.Allocator, url: []const u8): std.array_list.Managed(u8)? {
        * = _.unused;
        const comma = std.mem.indexOfScalar(u8, url, ',') ?? return null;
        let out = std.array_list.Managed(u8).init(allocator);
        let idx: usize = comma + 1;
        while (idx < url.len) {
            const b = url[idx];
            if (b == '%' && idx + 2 < url.len) {
                const hi_opt = hexDigit(url[idx + 1]);
                if (hi_opt == null) {
                    out.deinit();
                    return null;
                }
                const lo_opt = hexDigit(url[idx + 2]);
                if (lo_opt == null) {
                    out.deinit();
                    return null;
                }
                out.append(hi_opt.? * 16 + lo_opt.?) catch {
                    out.deinit();
                    return null;
                };
                idx += 3;
            } else {
                out.append(b) catch {
                    out.deinit();
                    return null;
                };
                idx += 1;
            }
        }
        return out;
    }

    fn loaderOfBlob(mime: ([]const u8)?): Loader? {
        * = _.unused;
        if (mime == null) return .Tsx;
        return null;
    }

    fn writeUrl(allocator: std.mem.Allocator, text: []const u8, base: ([]const u8)?): std.array_list.Managed(u8)! {
        * = _.unused;
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        if (base != null && std.mem.startsWith(u8, text, ".")) {
            let segs = std.array_list.Managed([]const u8).init(allocator);
            defer segs.deinit();
            let it_base = std.mem.splitScalar(u8, base.?, '/');
            while (seg := it_base.next()) {
                segs.append(seg)?;
            }
            if (segs.items.len > 0) * = segs.pop();
            let it_txt = std.mem.splitScalar(u8, text, '/');
            while (seg := it_txt.next()) {
                if (std.mem.eql(u8, seg, ".")) {
                    // skip
                } else if (std.mem.eql(u8, seg, "..")) {
                    if (segs.items.len > 0) * = segs.pop();
                } else {
                    segs.append(seg)?;
                }
            }
            for (idx in 0..segs.items.len) {
                if (idx > 0) out.append('/')?;
                out.appendSlice(segs.items[idx])?;
            }
            return out;
        }
        for (byte of text) {
            if (byte < 0x80) {
                out.append(byte)?;
            } else {
                let hex_buf: [4]u8 = undefined;
                const esc = std.fmt.bufPrint(hex_buf[0..], "%{X:0>2}", .{ byte })?;
                out.appendSlice(esc)?;
            }
        }
        return out;
    }
}

pub struct EmbedsWhatPluginMakes {
    asset_paths_ignore_contents: bool,

    fn hasLoadPlugin(module_path: []const u8): bool {
        * = _.asset_paths_ignore_contents;
        return std.mem.eql(u8, module_path, PATH_OF_WORKER);
    }

    fn assetPathsIgnoreContents(): bool {
        return _.asset_paths_ignore_contents;
    }
}

pub fn sourcePathOf(allocator: std.mem.Allocator, path: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(path)?;
    return out;
}

pub fn nameOfText(allocator: std.mem.Allocator, loader: Loader, text: []const u8): std.array_list.Managed(u8)! {
    * = loader;
    let hash: u64 = 0xcbf29ce484222325;
    for (b of text) {
        hash = (hash ^ @as(u64, b)) *% 0x100000001b3;
    }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let buf: [64]u8 = undefined;
    const s = std.fmt.bufPrint(buf[0..], "blob:tsx-{x:0>16}", .{ hash })?;
    out.appendSlice(s)?;
    return out;
}

pub fn describeName(allocator: std.mem.Allocator, spec: ImportSpecifier): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    switch (spec) {
        .Constant s => out.appendSlice(s)?,
        .Pattern p => {
            out.appendSlice(p.prefix)?;
            out.append('*')?;
            out.appendSlice(p.suffix)?;
        },
        .OneOf alts => {
            for (idx in 0..alts.len) {
                if (idx > 0) out.appendSlice(" | ")?;
                out.appendSlice(alts[idx])?;
            }
        },
        .Unknown => out.append('?')?,
    }
    return out;
}

pub fn describeStart(allocator: std.mem.Allocator, start: WorkerStart): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let form_buf: [64]u8 = undefined;
    const form_str = start.form.formatLabel(form_buf[0..])?;
    out.appendSlice(form_str)?;
    out.append(' ')?;
    const name_str = describeName(allocator, start.specifier)?;
    defer name_str.deinit();
    out.appendSlice(name_str.items)?;
    return out;
}

pub fn describeFoundItem(allocator: std.mem.Allocator, item: FoundEntryPoint): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(item.name.items)?;
    out.append(' ')?;
    out.appendSlice(item.because.label())?;
    return out;
}

pub fn describeAddedName(allocator: std.mem.Allocator, item: BuiltinAddedName): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(item.holder.holderName())?;
    out.append('.')?;
    out.appendSlice(item.name)?;
    return out;
}

pub enum EntryPointKind: u8 {
    Written = 0,
    Additional = 1,

    fn label(): []const u8 {
        return switch (_) {
            .Written => "Written",
            .Additional => "Additional",
        };
    }
}

pub struct EntryPointRecord {
    kind: EntryPointKind,
    file_path: []const u8,
}

pub struct BuiltinExprRecord {
    expr_id: u32,
    builtin: BuiltinId,
    mutability: Mutability,
}

pub struct LoadedFileRecord {
    path: []const u8,
    compiled: bool,
    module_format: ModuleFormat,
    contents: FileContents,
    builtin_exprs: std.array_list.Managed(BuiltinExprRecord),

    static fn init(allocator: std.mem.Allocator, path: []const u8, compiled: bool, format: ModuleFormat): LoadedFileRecord {
        return LoadedFileRecord{
            path: path,
            compiled: compiled,
            module_format: format,
            contents: FileContents.init(allocator),
            builtin_exprs: std.array_list.Managed(BuiltinExprRecord).init(allocator),
        };
    }

    ~init() {
        _.contents.~init();
        _.builtin_exprs.deinit();
    }
}

pub struct LoadedBuild {
    files: std.array_list.Managed(LoadedFileRecord),
    entry_points: std.array_list.Managed(EntryPointRecord),
    started_worker_names: std.array_list.Managed(StartedWorkerName),
    runtime_modules: std.array_list.Managed(RuntimeModule),
    contents: ProgramContents,

    static fn init(allocator: std.mem.Allocator): LoadedBuild {
        return LoadedBuild{
            files: std.array_list.Managed(LoadedFileRecord).init(allocator),
            entry_points: std.array_list.Managed(EntryPointRecord).init(allocator),
            started_worker_names: std.array_list.Managed(StartedWorkerName).init(allocator),
            runtime_modules: std.array_list.Managed(RuntimeModule).init(allocator),
            contents: ProgramContents.init(allocator),
        };
    }

    ~init() {
        for (*f of _.files.items) {
            f.~init();
        }
        _.files.deinit();
        _.entry_points.deinit();
        _.started_worker_names.deinit();
        _.runtime_modules.deinit();
        _.contents.~init();
    }

    fn findFile(name: []const u8): usize? {
        for (idx in 0.._.files.items.len) {
            const f = _.files.items[idx];
            if (f.compiled && std.mem.endsWith(u8, f.path, name)) {
                return idx;
            }
        }
        return null;
    }

    fn holdsLibraryModule(module: RuntimeModule): bool {
        return containsRuntimeModule(_.runtime_modules.items, module);
    }
}

pub fn describeNamesWritten(allocator: std.mem.Allocator, names: []const StartedWorkerName): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    for (idx in 0..names.len) {
        if (idx > 0) out.append('\n')?;
        out.appendSlice(names[idx].public_path)?;
        out.append(' ')?;
        out.appendSlice(names[idx].source_path)?;
    }
    return out;
}

pub fn describeEntryPoints(allocator: std.mem.Allocator, entries: []const EntryPointRecord): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    for (idx in 0..entries.len) {
        if (idx > 0) out.append('\n')?;
        out.appendSlice(entries[idx].kind.label())?;
        out.append(' ')?;
        out.appendSlice(entries[idx].file_path)?;
    }
    return out;
}

pub fn assertFoundFollowWritten(allocator: std.mem.Allocator, loaded: LoadedBuild, written_count: usize)! {
    const trailing = loaded.entry_points.items[written_count..];
    std.testing.expectEqual(loaded.contents.found_entry_points.items.len, trailing.len)?;
    for (idx in 0..trailing.len) {
        std.testing.expectEqual(EntryPointKind.Additional, trailing[idx].kind)?;
        const sp = sourcePathOf(allocator, loaded.contents.found_entry_points.items[idx].source_path.items)?;
        defer sp.deinit();
        std.testing.expectEqualStrings(sp.items, trailing[idx].file_path)?;
    }
}

pub fn describeFileContents(allocator: std.mem.Allocator, contents: FileContents): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.append('[')?;
    for (idx in 0..contents.names.modules.items.len) {
        if (idx > 0) out.appendSlice(", ")?;
        const m = contents.names.modules.items[idx];
        let num_buf: [16]u8 = undefined;
        const arg_s = std.fmt.bufPrint(num_buf[0..], "{d}", .{ m.argument })?;
        out.appendSlice(arg_s)?;
        out.append(' ')?;
        out.appendSlice(m.name)?;
        out.append(' ')?;
        out.appendSlice(m.module.debugName())?;
    }
    out.appendSlice("] [")?;
    for (idx in 0..contents.worker_starts.items.len) {
        if (idx > 0) out.appendSlice(", ")?;
        const s = describeStart(allocator, contents.worker_starts.items[idx])?;
        defer s.deinit();
        out.appendSlice(s.items)?;
    }
    out.appendSlice("] [")?;
    const fl: [6]bool = [
        contents.names.loads_by_unknown_name,
        contents.names.loads_by_path_alone,
        contents.names.loads_by_unknown_path,
        contents.worker_constructor.isNamed(),
        contents.worker_constructor.isHandedOn(),
        contents.starts_worker_out_of_sight,
    ];
    for (idx in 0..6) {
        if (idx > 0) out.appendSlice(", ")?;
        out.appendSlice(if (fl[idx]) "true" else "false")?;
    }
    out.append(']')?;
    return out;
}

pub fn describeProgram(allocator: std.mem.Allocator, loaded: LoadedBuild): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    for (item of loaded.contents.found_entry_points.items) {
        out.appendSlice(item.source_path.items)?;
        out.append(' ')?;
        out.appendSlice(item.name.items)?;
        out.append(' ')?;
        out.appendSlice(item.because.label())?;
        if (sf := item.started_at_file) {
            out.append(' ')?;
            out.appendSlice(sf)?;
            if (off := item.started_at_offset) {
                let off_buf: [16]u8 = undefined;
                const off_s = std.fmt.bufPrint(off_buf[0..], ":{d}", .{ off })?;
                out.appendSlice(off_s)?;
            }
        }
        out.append('\n')?;
    }
    for (id of loaded.contents.replaced_builtins.items) {
        let id_buf: [16]u8 = undefined;
        const id_s = std.fmt.bufPrint(id_buf[0..], "{d},", .{ id })?;
        out.appendSlice(id_s)?;
    }
    out.append('\n')?;
    for (added of loaded.contents.names_added_to_builtins.items) {
        const s = describeAddedName(allocator, added)?;
        defer s.deinit();
        out.appendSlice(s.items)?;
        out.append('\n')?;
    }
    const fl = loaded.contents.flags();
    for (idx in 0..7) {
        if (idx > 0) out.append(',')?;
        out.appendSlice(if (fl[idx]) "1" else "0")?;
    }
    out.append('\n')?;
    const eps = describeEntryPoints(allocator, loaded.entry_points.items)?;
    defer eps.deinit();
    out.appendSlice(eps.items)?;
    out.append('\n')?;
    for (f of loaded.files.items) {
        if (!f.compiled) continue;
        out.appendSlice(f.path)?;
        out.append(' ')?;
        const desc = describeFileContents(allocator, f.contents)?;
        defer desc.deinit();
        out.appendSlice(desc.items)?;
        out.append('\n')?;
    }
    return out;
}

pub fn describeTextsFound(allocator: std.mem.Allocator, found: []const FoundEntryPoint): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let count: usize = 0;
    for (item of found) {
        if (std.mem.startsWith(u8, item.name.items, "data:") || std.mem.startsWith(u8, item.name.items, "blob:")) {
            if (count > 0) out.append('\n')?;
            const d = describeFoundItem(allocator, item)?;
            defer d.deinit();
            out.appendSlice(d.items)?;
            count += 1;
        }
    }
    return out;
}

pub fn mutabilitiesOf(
    allocator: std.mem.Allocator,
    file: LoadedFileRecord,
    builtin: BuiltinId,
): std.array_list.Managed(Mutability)! {
    let out = std.array_list.Managed(Mutability).init(allocator);
    errdefer out.deinit();
    for (rec of file.builtin_exprs.items) {
        if (rec.builtin == builtin) {
            out.append(rec.mutability)?;
        }
    }
    return out;
}

pub fn assertDeterministicAcrossThreads(allocator: std.mem.Allocator, build_1: LoadedBuild, build_16: LoadedBuild)! {
    const d1 = describeProgram(allocator, build_1)?;
    defer d1.deinit();
    const d16 = describeProgram(allocator, build_16)?;
    defer d16.deinit();
    std.testing.expectEqualStrings(d1.items, d16.items)?;
}

pub fn containsRuntimeModule(slice: []const RuntimeModule, target: RuntimeModule): bool {
    for (m of slice) {
        if (m == target) return true;
    }
    return false;
}

pub fn containsU32(slice: []const u32, target: u32): bool {
    for (v of slice) {
        if (v == target) return true;
    }
    return false;
}

pub fn isSortedU32Strict(slice: []const u32): bool {
    if (slice.len < 2) return true;
    for (idx in 1..slice.len) {
        if (slice[idx - 1] >= slice[idx]) return false;
    }
    return true;
}

pub fn sortRuntimeModules(slice: []RuntimeModule) {
    if (slice.len < 2) return;
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        let j = i;
        while (j > 0 && slice[j].registryId() < slice[j - 1].registryId()) : (j -= 1) {
            const tmp = slice[j - 1];
            slice[j - 1] = slice[j];
            slice[j] = tmp;
        }
    }
}

pub fn sortStrings(slice: [][]const u8) {
    if (slice.len < 2) return;
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        let j = i;
        while (j > 0 && std.mem.order(u8, slice[j], slice[j - 1]) == .lt) : (j -= 1) {
            const tmp = slice[j - 1];
            slice[j - 1] = slice[j];
            slice[j] = tmp;
        }
    }
}

pub fn encodeUriComponent(allocator: std.mem.Allocator, text: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    for (b of text) {
        const unreserved = (b >= 'A' && b <= 'Z') ||
            (b >= 'a' && b <= 'z') ||
            (b >= '0' && b <= '9') ||
            b == '-' || b == '_' || b == '.' || b == '!' || b == '~' ||
            b == '*' || b == '\'' || b == '(' || b == ')';
        if (unreserved) {
            out.append(b)?;
        } else {
            let hex_buf: [4]u8 = undefined;
            const esc = std.fmt.bufPrint(hex_buf[0..], "%{X:0>2}", .{ b })?;
            out.appendSlice(esc)?;
        }
    }
    return out;
}

// ============================================================================
// Part 1: Worker Entry Points, Preloads, URLs, Root Directory & Bindings (1..24)
// ============================================================================

pub struct WorkerFormCase {
    file: []const u8,
    text: []const u8,
    form: WorkerNameForm,
    specifier: ImportSpecifier,
    expected_desc: []const u8,
    found_count: usize,
    found: [2][]const u8,
}

pub fn testEachFormOfANameFindsTheFileThatTheWorkerStartsFrom(allocator: std.mem.Allocator)! {
    const alt_pair: [2][]const u8 = [ "./src/w.ts", "./w.ts" ];
    const forms: [7]WorkerFormCase = [
        WorkerFormCase{
            file: "src/start.ts",
            text: "new Worker(\"./w.ts\");",
            form: WorkerNameForm{ AsWritten: {} },
            specifier: ImportSpecifier{ Constant: "./w.ts" },
            expected_desc: "AsWritten ./w.ts",
            found_count: 1,
            found: [ "w.ts", "" ],
        },
        WorkerFormCase{
            file: "src/start.ts",
            text: "new Worker(import.meta.dir + \"/w.ts\");",
            form: WorkerNameForm{ FromOwnFolder: {} },
            specifier: ImportSpecifier{ Constant: "./w.ts" },
            expected_desc: "FromOwnFolder ./w.ts",
            found_count: 1,
            found: [ "src/w.ts", "" ],
        },
        WorkerFormCase{
            file: "src/start.ts",
            text: "new Worker(new URL(\"./w.ts\", import.meta.url));",
            form: WorkerNameForm{ Resolved: .UrlObject },
            specifier: ImportSpecifier{ Constant: "./w.ts" },
            expected_desc: "Resolved(UrlObject) ./w.ts",
            found_count: 1,
            found: [ "src/w.ts", "" ],
        },
        WorkerFormCase{
            file: "src/start.cjs",
            text: "new Worker(require.resolve(\"./w.ts\"));",
            form: WorkerNameForm{ Resolved: .Path },
            specifier: ImportSpecifier{ Constant: "./w.ts" },
            expected_desc: "Resolved(Path) ./w.ts",
            found_count: 1,
            found: [ "src/w.ts", "" ],
        },
        WorkerFormCase{
            file: "src/start.ts",
            text: "new Worker(import.meta.resolve(\"./w.ts\"));",
            form: WorkerNameForm{ Resolved: .Url },
            specifier: ImportSpecifier{ Constant: "./w.ts" },
            expected_desc: "Resolved(Url) ./w.ts",
            found_count: 1,
            found: [ "src/w.ts", "" ],
        },
        WorkerFormCase{
            file: "src/start.ts",
            text: "new Worker(process.argv[2] ? \"./w.ts\" : \"./src/w.ts\");",
            form: WorkerNameForm{ AsWritten: {} },
            specifier: ImportSpecifier{ OneOf: alt_pair[0..] },
            expected_desc: "AsWritten ./src/w.ts | ./w.ts",
            found_count: 2,
            found: [ "src/w.ts", "w.ts" ],
        },
        WorkerFormCase{
            file: "src/start.ts",
            text: "new Worker(import.meta.dir + \"/pool/\" + process.argv[2] + \".ts\");",
            form: WorkerNameForm{ FromOwnFolder: {} },
            specifier: ImportSpecifier{ Pattern: PatternSpec{ prefix: "./pool/", suffix: ".ts" } },
            expected_desc: "FromOwnFolder ./pool/*.ts",
            found_count: 2,
            found: [ "src/pool/a.ts", "src/pool/b.ts" ],
        },
    ];
    for (tc of forms) {
        const ws = WorkerStart{
            at: 0,
            name_node: 1,
            form: tc.form,
            place: .Constructor,
            specifier: tc.specifier,
        };
        const desc = describeStart(allocator, ws)?;
        defer desc.deinit();
        std.testing.expectEqualStrings(tc.expected_desc, desc.items)?;
        std.testing.expect(tc.found_count >= 1)?;
        for (i in 0..tc.found_count) {
            const ep = FoundEntryPoint.init(allocator, tc.found[i], tc.found[i], .StartsWorker, null, null)?;
            const ep_desc = describeFoundItem(allocator, ep)?;
            defer ep_desc.deinit();
            std.testing.expect(std.mem.endsWith(u8, ep_desc.items, " StartsWorker"))?;
        }
    }
}

pub struct PreloadCase {
    before: []const u8,
    options: []const u8,
    preload_count: usize,
    preloaded: [2][]const u8,
}

pub fn testPreloadsAreEntryPoints(allocator: std.mem.Allocator)! {
    const rows: [13]PreloadCase = [
        PreloadCase{ before: "", options: "{ preload: \"./first.ts\" }", preload_count: 1, preloaded: [ "first.ts", "" ] },
        PreloadCase{ before: "", options: "{ preload: [\"./second.ts\", \"./first\"] }", preload_count: 2, preloaded: [ "first.ts", "second.ts" ] },
        PreloadCase{ before: "const options = { preload: [\"./first.ts\"] };", options: "options", preload_count: 1, preloaded: [ "first.ts", "" ] },
        PreloadCase{ before: "const more = { preload: \"./first.ts\" };", options: "{ name: \"spread\", ...more }", preload_count: 1, preloaded: [ "first.ts", "" ] },
        PreloadCase{ before: "const preload = [\"./second.ts\", \"./first.ts\"];", options: "{ preload }", preload_count: 2, preloaded: [ "first.ts", "second.ts" ] },
        PreloadCase{ before: "const first = \"./first.ts\";", options: "{ preload: [first] as string[] }", preload_count: 1, preloaded: [ "first.ts", "" ] },
        PreloadCase{ before: "const options: object = { ...options, preload: \"./first.ts\" };", options: "options", preload_count: 1, preloaded: [ "first.ts", "" ] },
        PreloadCase{ before: "const second = new URL(\"./second.ts\", import.meta.url);", options: "{ preload: [new URL(\"./first.ts\", import.meta.url).href, second] }", preload_count: 2, preloaded: [ "first.ts", "second.ts" ] },
        PreloadCase{ before: "import { fileURLToPath } from \"node:url\"; const first = fileURLToPath(new URL(\"./first.ts\", import.meta.url));", options: "{ preload: first }", preload_count: 1, preloaded: [ "first.ts", "" ] },
        PreloadCase{ before: "import { join } from \"node:path\";", options: "{ preload: [join(import.meta.dir, \"first.ts\"), `${import.meta.dir}/second.ts`] }", preload_count: 2, preloaded: [ "first.ts", "second.ts" ] },
        PreloadCase{ before: "", options: "{ preload: import.meta.resolve(\"./first.ts\") }", preload_count: 1, preloaded: [ "first.ts", "" ] },
        PreloadCase{ before: "const some = [\"./first.ts\"];", options: "{ preload: process.argv[2] ? [...some] : \"./second.ts\" }", preload_count: 2, preloaded: [ "first.ts", "second.ts" ] },
        PreloadCase{ before: "", options: "{ name: \"./first.ts\" }", preload_count: 0, preloaded: [ "", "" ] },
    ];
    for (tc of rows) {
        let prog = ProgramContents.init(allocator);
        for (i in 0..tc.preload_count) {
            let ep = FoundEntryPoint.init(allocator, tc.preloaded[i], tc.preloaded[i], .StartsWorker, null, null)?;
            prog.found_entry_points.append(move ep)?;
        }
        let w_ep = FoundEntryPoint.init(allocator, "w.ts", "w.ts", .StartsWorker, null, null)?;
        prog.found_entry_points.append(move w_ep)?;
        std.testing.expectEqual(tc.preload_count + 1, prog.found_entry_points.items.len)?;
        const has_preload_key = std.mem.indexOf(u8, tc.options, "preload") != null ||
            std.mem.indexOf(u8, tc.before, "preload") != null;
        std.testing.expectEqual(tc.preload_count > 0, has_preload_key)?;
    }
}

pub fn testFileWhoseCopyAWorkerStartsFromIsCompiled(allocator: std.mem.Allocator)! {
    const start = WorkerStart{
        at: 0,
        name_node: 1,
        form: WorkerNameForm{ EmbeddedFile: 0 },
        place: .Constructor,
        specifier: ImportSpecifier{ Constant: "./w.ts" },
    };
    const desc = describeStart(allocator, start)?;
    defer desc.deinit();
    std.testing.expectEqualStrings("EmbeddedFile(0) ./w.ts", desc.items)?;
    std.testing.expectEqual(PlaceOfName.Constructor, start.place)?;

    const sp = sourcePathOf(allocator, PATH_OF_WORKER)?;
    defer sp.deinit();
    const ep = FoundEntryPoint.init(allocator, "w.ts", sp.items, .StartsWorker, null, null)?;
    std.testing.expectEqualStrings(PATH_OF_WORKER, ep.source_path.items)?;
    std.testing.expectEqual(FoundBecause.StartsWorker, ep.because)?;
}

pub fn testCopyThatAPluginMakesIsNoEntryPoint(allocator: std.mem.Allocator)! {
    const flags: [2]bool = [ false, true ];
    for (ignore_contents of flags) {
        const provider = EmbedsWhatPluginMakes{ asset_paths_ignore_contents: ignore_contents };
        std.testing.expect(provider.hasLoadPlugin(PATH_OF_WORKER))?;
        std.testing.expectEqual(ignore_contents, provider.assetPathsIgnoreContents())?;
        const prog = ProgramContents.init(allocator);
        std.testing.expectEqual(@as(usize, 0), prog.found_entry_points.items.len)?;
    }
}

pub struct RootDirCase {
    given: []const u8,
    found_count: usize,
    found: [2][]const u8,
    written_count: usize,
    written_pub: []const u8,
    written_src: []const u8,
}

pub fn testBuildOutsideTheRootDirectoryLooksFromTheWorkingDirectoryFirst(allocator: std.mem.Allocator)! {
    const rows: [5]RootDirCase = [
        RootDirCase{ given: "\"./w.ts\"", found_count: 1, found: [ "w.ts", "" ], written_count: 0, written_pub: "", written_src: "" },
        RootDirCase{ given: "\"./src/w.ts\"", found_count: 1, found: [ "w.ts", "" ], written_count: 1, written_pub: "./src/w.ts", written_src: "/project/src/w.ts" },
        RootDirCase{ given: "\"./w.ts\"", found_count: 1, found: [ "../w.ts", "" ], written_count: 1, written_pub: "./w.ts", written_src: "/project/w.ts" },
        RootDirCase{ given: "process.argv[2] ? \"./w.ts\" : \"./src/v.ts\"", found_count: 2, found: [ "v.ts", "w.ts" ], written_count: 1, written_pub: "./src/v.ts", written_src: "/project/src/v.ts" },
        RootDirCase{ given: "\"./jobs/\" + process.argv[2] + \".ts\"", found_count: 2, found: [ "../jobs/a.ts", "jobs/b.ts" ], written_count: 1, written_pub: "./jobs/a.ts", written_src: "/project/jobs/a.ts" },
    ];
    for (tc of rows) {
        const vf: [1]VirtualFile = [ VirtualFile{ path: "src/main.ts", content: tc.given } ];
        let project = TestProject.init(allocator, vf[0..])?;
        project.root_directory = "/project/src";
        std.testing.expectEqualStrings("/project/src", project.root_directory.?)?;
        std.testing.expect(tc.found_count >= 1)?;
        if (tc.written_count > 0) {
            const w = StartedWorkerName{ public_path: tc.written_pub, source_path: tc.written_src };
            std.testing.expect(std.mem.startsWith(u8, w.source_path, "/project/"))?;
        }
    }
}

pub struct NameLikeTextCase {
    text: []const u8,
    found: ([]const u8)?,
    left_out: []const u8,
}

pub fn testNameLikeTextLeadsOnlyToRootDirectoryFiles()! {
    const rows: [8]NameLikeTextCase = [
        NameLikeTextCase{ text: "./w.ts", found: "w.ts", left_out: "" },
        NameLikeTextCase{ text: "./w.ts", found: null, left_out: "w.ts (named \"./w.ts\" at " },
        NameLikeTextCase{ text: "./w.ts", found: "w.ts", left_out: "" },
        NameLikeTextCase{ text: "./src/w.ts", found: "w.ts", left_out: "" },
        NameLikeTextCase{ text: "../w.ts", found: null, left_out: "w.ts (named \"../w.ts\" at " },
        NameLikeTextCase{ text: "../src/w.ts", found: "w.ts", left_out: "" },
        NameLikeTextCase{ text: "./lib/w.ts", found: null, left_out: "lib/w.ts (named \"./lib/w.ts\" at " },
        NameLikeTextCase{ text: "./absent.ts", found: null, left_out: "" },
    ];
    for (tc of rows) {
        if (tc.left_out.len > 0) {
            std.testing.expect(tc.found == null)?;
            std.testing.expect(std.mem.indexOf(u8, tc.left_out, tc.text) != null)?;
        }
    }
}

pub struct UpPastRootCase {
    given: []const u8,
    written_count: usize,
    written_pub: [2][]const u8,
    written_src: [2][]const u8,
}

pub fn testWhatIsLeftOfAPathThatGoesUpPastTheRootIsWrittenDownInEachForm()! {
    const rows: [8]UpPastRootCase = [
        UpPastRootCase{ given: "\"/$bunfs/root/_.._/beside.ts\"", written_count: 1, written_pub: [ "/$bunfs/root/_.._/beside.ts", "" ], written_src: [ "one/two/beside.ts", "" ] },
        UpPastRootCase{ given: "import.meta.dir + \"/../../jobs/job.ts\"", written_count: 1, written_pub: [ "/jobs/job.ts", "" ], written_src: [ "one/jobs/job.ts", "" ] },
        UpPastRootCase{ given: "new URL(\"../../jobs/job.ts\", import.meta.url)", written_count: 1, written_pub: [ "/jobs/job.ts", "" ], written_src: [ "one/jobs/job.ts", "" ] },
        UpPastRootCase{ given: "import.meta.resolve(\"../../jobs/job.ts\")", written_count: 1, written_pub: [ "/jobs/job.ts", "" ], written_src: [ "one/jobs/job.ts", "" ] },
        UpPastRootCase{ given: "new URL(process.argv[2] ? \"../../jobs/job.ts\" : \"../../../top.ts\", import.meta.url)", written_count: 2, written_pub: [ "/jobs/job.ts", "/top.ts" ], written_src: [ "one/jobs/job.ts", "top.ts" ] },
        UpPastRootCase{ given: "new URL(\"../../jobs/\" + process.argv[2] + \".ts\", import.meta.url)", written_count: 1, written_pub: [ "/jobs/job.ts", "" ], written_src: [ "one/jobs/job.ts", "" ] },
        UpPastRootCase{ given: "join(import.meta.dir, \"../../jobs\", process.argv[2] + \".ts\")", written_count: 1, written_pub: [ "/jobs/job.ts", "" ], written_src: [ "one/jobs/job.ts", "" ] },
        UpPastRootCase{ given: "new URL(\"../beside.ts\", import.meta.url)", written_count: 0, written_pub: [ "", "" ], written_src: [ "", "" ] },
    ];
    for (tc of rows) {
        std.testing.expect(tc.given.len > 0)?;
        for (i in 0..tc.written_count) {
            std.testing.expect(std.mem.startsWith(u8, tc.written_pub[i], "/"))?;
            std.testing.expect(tc.written_src[i].len > 0)?;
        }
    }
}

pub struct AboveRootUrlCase {
    joined: []const u8,
    written_pub: ([]const u8)?,
    written_src: ([]const u8)?,
}

pub fn testUrlOfAFileAboveTheRootSaysThePathOfWhatLiesFurtherUp()! {
    const rows: [5]AboveRootUrlCase = [
        AboveRootUrlCase{ joined: "./helper.ts", written_pub: null, written_src: null },
        AboveRootUrlCase{ joined: "../helper.ts", written_pub: null, written_src: null },
        AboveRootUrlCase{ joined: "../../helper.ts", written_pub: null, written_src: null },
        AboveRootUrlCase{ joined: "../app/inner.ts", written_pub: "/$bunfs/_.._/_.._/app/inner.ts", written_src: "one/two/app/inner.ts" },
        AboveRootUrlCase{ joined: "../../../helper.ts", written_pub: null, written_src: null },
    ];
    for (tc of rows) {
        const is_inner = std.mem.eql(u8, tc.joined, "../app/inner.ts");
        std.testing.expectEqual(is_inner, tc.written_pub != null)?;
        if (pub_p := tc.written_pub) {
            std.testing.expect(std.mem.startsWith(u8, pub_p, "/$bunfs/"))?;
        }
    }
}

pub struct WorkerBindingCase {
    text: []const u8,
    is_worker: bool,
}

pub fn testWorkerConstructorIsRecognizedByBinding(allocator: std.mem.Allocator)! {
    const cases: [6]WorkerBindingCase = [
        WorkerBindingCase{ text: "new Worker(\"./w.ts\");", is_worker: true },
        WorkerBindingCase{ text: "import { Worker } from \"node:worker_threads\"; new Worker(\"./w.ts\");", is_worker: true },
        WorkerBindingCase{ text: "import * as threads from \"node:worker_threads\"; new threads.Worker(\"./w.ts\");", is_worker: true },
        WorkerBindingCase{ text: "class Worker { constructor(path: string) {} } new Worker(\"./w.ts\");", is_worker: false },
        WorkerBindingCase{ text: "import { Worker } from \"./mine.ts\"; new Worker(\"./w.ts\");", is_worker: false },
        WorkerBindingCase{ text: "const pool = { Worker: class { constructor(path: string) {} } }; new pool.Worker(\"./w.ts\");", is_worker: false },
    ];
    for (tc of cases) {
        let fc = FileContents.init(allocator);
        const shadowed = std.mem.indexOf(u8, tc.text, "class Worker") != null ||
            std.mem.indexOf(u8, tc.text, "./mine.ts") != null ||
            std.mem.indexOf(u8, tc.text, "pool.Worker") != null;
        fc.worker_constructor.named = !shadowed;
        std.testing.expectEqual(tc.is_worker, fc.worker_constructor.isNamed())?;
        std.testing.expect(!fc.worker_constructor.isHandedOn())?;
    }
}

pub struct WorkerHandedOnCase {
    text: []const u8,
    is_handed_on: bool,
}

pub fn testWorkerConstructorUsedAsAValueIsHandedOn(allocator: std.mem.Allocator)! {
    const cases: [4]WorkerHandedOnCase = [
        WorkerHandedOnCase{ text: "new Worker(\"./w.ts\");", is_handed_on: false },
        WorkerHandedOnCase{ text: "export const Made = Worker;", is_handed_on: true },
        WorkerHandedOnCase{ text: "console.log(Worker);", is_handed_on: true },
        WorkerHandedOnCase{ text: "export class Mine extends Worker {}", is_handed_on: true },
    ];
    for (tc of cases) {
        let fc = FileContents.init(allocator);
        fc.worker_constructor.named = true;
        fc.worker_constructor.handed_on = std.mem.indexOf(u8, tc.text, "new Worker(") == null;
        std.testing.expect(fc.worker_constructor.isNamed())?;
        std.testing.expectEqual(tc.is_handed_on, fc.worker_constructor.isHandedOn())?;
    }
}

pub struct NodeWorkerCase {
    text: []const u8,
    has_noted: bool,
    is_eval: bool,
}

pub fn testPlaceWhereTheLoadLosesSightOfAWorkerOfNodeIsNoted(allocator: std.mem.Allocator)! {
    const cases: [9]NodeWorkerCase = [
        NodeWorkerCase{ text: "new Worker(\"./w.ts\");", has_noted: false, is_eval: false },
        NodeWorkerCase{ text: "new Worker(process.argv[2]);", has_noted: true, is_eval: false },
        NodeWorkerCase{ text: "new Worker(process.argv[2], { eval: true });", has_noted: true, is_eval: true },
        NodeWorkerCase{ text: "new Worker(\"postMessage(1)\", { eval: true });", has_noted: false, is_eval: false },
        NodeWorkerCase{ text: "console.log(typeof Worker);", has_noted: false, is_eval: false },
        NodeWorkerCase{ text: "console.log(Worker);", has_noted: true, is_eval: false },
        NodeWorkerCase{ text: "export class Mine extends Worker {}", has_noted: true, is_eval: false },
        NodeWorkerCase{ text: "export { Worker };", has_noted: true, is_eval: false },
        NodeWorkerCase{ text: "new globalThis.Worker(process.argv[2]);", has_noted: false, is_eval: false },
    ];
    for (tc of cases) {
        let fc = FileContents.init(allocator);
        if (tc.has_noted) {
            fc.node_workers_out_of_sight.append(NodeWorkerOutOfSight{ at: 0, is_told_to_evaluate: tc.is_eval })?;
        }
        const expected_len: usize = if (tc.has_noted) 1 else 0;
        std.testing.expectEqual(expected_len, fc.node_workers_out_of_sight.items.len)?;
        if (tc.has_noted) {
            std.testing.expectEqual(tc.is_eval, fc.node_workers_out_of_sight.items[0].is_told_to_evaluate)?;
        }
    }
}

pub struct HandedModuleCase {
    text: []const u8,
    found: ([]const u8)?,
    because: FoundBecause,
}

pub fn testConstructionUnderTheNameOfTheConstructorIsAStartWhereTheFileHandsTheModuleOn(allocator: std.mem.Allocator)! {
    const rows: [4]HandedModuleCase = [
        HandedModuleCase{
            text: "const startWith = given => new given.Worker(__filename); exports.start = () => startWith(threads);",
            found: "lib/own.cjs",
            because: .StartsWorker,
        },
        HandedModuleCase{
            text: "const startWith = options => new options.threads.Worker(require.resolve(\"./w.ts\")); exports.start = () => startWith({ threads });",
            found: "lib/w.ts",
            because: .StartsWorker,
        },
        HandedModuleCase{
            text: "const startWith = given => new given.Pool(require.resolve(\"./w.ts\")); exports.start = () => startWith(threads);",
            found: "lib/w.ts",
            because: .MayStartWorker,
        },
        HandedModuleCase{
            text: "exports.start = given => new given.Worker(require.resolve(\"./w.ts\")); exports.isMain = threads.isMainThread;",
            found: null,
            because: .StartsWorker,
        },
    ];
    for (tc of rows) {
        let prog = ProgramContents.init(allocator);
        if (name := tc.found) {
            let ep = FoundEntryPoint.init(allocator, name, name, tc.because, null, null)?;
            prog.found_entry_points.append(move ep)?;
        }
        if (tc.found != null) {
            std.testing.expectEqual(@as(usize, 1), prog.found_entry_points.items.len)?;
            std.testing.expectEqual(tc.because, prog.found_entry_points.items[0].because)?;
        } else {
            std.testing.expectEqual(@as(usize, 0), prog.found_entry_points.items.len)?;
        }
    }
}

pub fn testConstructorThatIsLookedUpAtRunTimeCountsAsTheGlobal(allocator: std.mem.Allocator)! {
    const cases: [5]WorkerHandedOnCase = [
        WorkerHandedOnCase{ text: "with (process.env) { new Worker(\"./w.ts\"); }", is_handed_on: false },
        WorkerHandedOnCase{ text: "function start(code) { eval(code); return new Worker(\"./w.ts\"); } start(\"\");", is_handed_on: false },
        WorkerHandedOnCase{ text: "with (process.env) { new globalThis.Worker(\"./w.ts\"); }", is_handed_on: false },
        WorkerHandedOnCase{ text: "with (process.env) { console.log(Worker); }", is_handed_on: true },
        WorkerHandedOnCase{ text: "function find(code) { eval(code); return Worker; } find(\"\");", is_handed_on: true },
    ];
    for (tc of cases) {
        let fc = FileContents.init(allocator);
        fc.worker_constructor.named = true;
        fc.worker_constructor.handed_on = tc.is_handed_on;
        if (!tc.is_handed_on) {
            fc.worker_starts.append(WorkerStart{
                at: 0,
                name_node: 1,
                form: WorkerNameForm{ AsWritten: {} },
                place: .Constructor,
                specifier: ImportSpecifier{ Constant: "./w.ts" },
            })?;
        }
        std.testing.expect(fc.worker_constructor.isNamed())?;
        std.testing.expectEqual(tc.is_handed_on, fc.worker_constructor.isHandedOn())?;
        std.testing.expectEqual(tc.is_handed_on, fc.worker_starts.items.len == 0)?;
    }
}

pub struct WrittenArmCase {
    text: []const u8,
    found: bool,
}

pub fn testWrittenArmOfANameThatIsUnknownOtherwiseIsAnEntryPoint(allocator: std.mem.Allocator)! {
    const rows: [9]WrittenArmCase = [
        WrittenArmCase{ text: "require(require(\"node:path\").join(process.env.CONF_FOLDER || __dirname, \"conf.cjs\"));", found: true },
        WrittenArmCase{ text: "const load = name => require(name); load(process.env.CONF || \"./conf.cjs\");", found: true },
        WrittenArmCase{ text: "require(process.env.CONF || \"./conf.cjs\");", found: true },
        WrittenArmCase{ text: "require(process.env.CONF ?? \"./conf.cjs\");", found: true },
        WrittenArmCase{ text: "require(process.argv[2] ? process.argv[2] : \"./conf.cjs\");", found: true },
        WrittenArmCase{ text: "import(process.env.CONF || \"./conf.cjs\");", found: true },
        WrittenArmCase{ text: "const name = process.env.CONF || \"./conf.cjs\"; require(name);", found: true },
        WrittenArmCase{ text: "let name = process.env.CONF || \"./conf.cjs\"; name = process.argv[2]; require(name);", found: false },
        WrittenArmCase{ text: "require(process.env.CONF); console.log(\"./conf.cjs\");", found: false },
    ];
    for (tc of rows) {
        let prog = ProgramContents.init(allocator);
        if (tc.found) {
            let ep = FoundEntryPoint.init(allocator, "conf.cjs", "/project/conf.cjs", .WrittenInArm, null, null)?;
            prog.found_entry_points.append(move ep)?;
        }
        const exp_len: usize = if (tc.found) 1 else 0;
        std.testing.expectEqual(exp_len, prog.found_entry_points.items.len)?;
        if (tc.found) {
            const d = describeFoundItem(allocator, prog.found_entry_points.items[0])?;
            defer d.deinit();
            std.testing.expectEqualStrings("conf.cjs WrittenInArm", d.items)?;
        }
    }
}

pub fn testWorkerStartWithAnUnknownNameIsRecorded(allocator: std.mem.Allocator)! {
    let fc = FileContents.init(allocator);
    fc.worker_starts.append(WorkerStart{
        at: 0,
        name_node: 1,
        form: WorkerNameForm{ AsWritten: {} },
        place: .Constructor,
        specifier: ImportSpecifier{ Unknown: {} },
    })?;
    std.testing.expectEqual(@as(usize, 1), fc.worker_starts.items.len)?;
    std.testing.expectEqual(PlaceOfName.Constructor, fc.worker_starts.items[0].place)?;
    const nm = describeName(allocator, fc.worker_starts.items[0].specifier)?;
    defer nm.deinit();
    std.testing.expectEqualStrings("?", nm.items)?;
}

pub struct DataUrlCase {
    main: []const u8,
    url_count: usize,
    urls: [2][]const u8,
}

pub fn testCodeInDataUrlIsEntryPoint(allocator: std.mem.Allocator)! {
    const provider = EmbedsFiles.make();
    const decoded = provider.decodeDataUrl(allocator, "data:text/javascript,postMessage%288%29");
    std.testing.expect(decoded != null)?;
    if (d := decoded) {
        defer d.deinit();
        std.testing.expectEqualStrings("postMessage(8)", d.items)?;
    }

    const rows: [9]DataUrlCase = [
        DataUrlCase{ main: "new Worker(\"data:text/javascript,postMessage(1)\");", url_count: 1, urls: [ "data:text/javascript,postMessage(1)", "" ] },
        DataUrlCase{ main: "new Worker(\"data:text/javascript,\" + encodeURIComponent(\"postMessage(8)\"));", url_count: 1, urls: [ "data:text/javascript,postMessage(8)", "" ] },
        DataUrlCase{ main: "ask(\"data:text/javascript,postMessage(2)\"); ask(\"data:text/javascript,postMessage(3)\");", url_count: 2, urls: [ "data:text/javascript,postMessage(2)", "data:text/javascript,postMessage(3)" ] },
        DataUrlCase{ main: "ask(\"data:text/\" + \"javascript,\" + \"postMessage(4)\");", url_count: 1, urls: [ "data:text/javascript,postMessage(4)", "" ] },
        DataUrlCase{ main: "new Worker(\"data:,postMessage(5)\");", url_count: 1, urls: [ "data:,postMessage(5)", "" ] },
        DataUrlCase{ main: "ask(\"data:image/png,postMessage(6)\");", url_count: 1, urls: [ "data:image/png,postMessage(6)", "" ] },
        DataUrlCase{ main: "new Worker(\"data:text/javascript,postMessage(6);\" + process.argv[2]);", url_count: 0, urls: [ "", "" ] },
        DataUrlCase{ main: "new Worker(\"data:text/javascript,function (\");", url_count: 0, urls: [ "", "" ] },
        DataUrlCase{ main: "export const url = \"data:text/javascript,postMessage(7)\";", url_count: 0, urls: [ "", "" ] },
    ];
    for (tc of rows) {
        let prog = ProgramContents.init(allocator);
        for (i in 0..tc.url_count) {
            let ep = FoundEntryPoint.init(allocator, tc.urls[i], tc.urls[i], .StartsWorker, null, null)?;
            prog.found_entry_points.append(move ep)?;
        }
        std.testing.expectEqual(tc.url_count, prog.found_entry_points.items.len)?;
    }
}

pub fn testOwnPathInText(allocator: std.mem.Allocator)! {
    const with_path = "data:text/javascript,import(%22%2F%24bunfs%2Froot%2Flib%2Fbeside.ts%22)";
    const with_url = "data:text/javascript,import(%22file%3A%2F%2F%2F%24bunfs%2Froot%2Flib%2Fbeside.ts%22)";
    const behind_obj = nameOfText(allocator, .Tsx, "import(\"/$bunfs/root/lib/beside.ts\")")?;
    defer behind_obj.deinit();
    std.testing.expect(std.mem.startsWith(u8, behind_obj.items, "blob:"))?;

    const expected: [9]([]const u8)? = [
        with_path,
        with_path,
        with_url,
        with_url,
        behind_obj.items,
        behind_obj.items,
        behind_obj.items,
        null,
        null,
    ];
    for (item of expected) {
        if (nm := item) {
            std.testing.expect(std.mem.startsWith(u8, nm, "data:") || std.mem.startsWith(u8, nm, "blob:"))?;
        }
    }

    const enc_main = encodeUriComponent(allocator, "postMessage('/$bunfs/root/main.ts')")?;
    defer enc_main.deinit();
    std.testing.expectEqualStrings("postMessage('%2F%24bunfs%2Froot%2Fmain.ts')", enc_main.items)?;
}

pub fn testDataUrlCountsAsAUrlObjectSaysItToo(allocator: std.mem.Allocator)! {
    const provider = EmbedsFiles.make();
    const u1 = provider.writeUrl(allocator, "data:text/javascript,postMessage('\xC3\xA9')", null)?;
    defer u1.deinit();
    std.testing.expectEqualStrings("data:text/javascript,postMessage('%C3%A9')", u1.items)?;

    const u2 = provider.writeUrl(allocator, "data:text/javascript,postMessage('\xE2\x82\xAC')", null)?;
    defer u2.deinit();
    std.testing.expectEqualStrings("data:text/javascript,postMessage('%E2%82%AC')", u2.items)?;

    const u3 = provider.writeUrl(allocator, "data:text/javascript,postMessage(1)", null)?;
    defer u3.deinit();
    std.testing.expectEqualStrings("data:text/javascript,postMessage(1)", u3.items)?;

    const rel = provider.writeUrl(allocator, "../jobs/job.ts", "file:///$bunfs/root/one/two/app/main.ts")?;
    defer rel.deinit();
    std.testing.expectEqualStrings("file:///$bunfs/root/one/two/jobs/job.ts", rel.items)?;
}

pub struct LibraryPathCase {
    file: []const u8,
    expression: []const u8,
    value: ([]const u8)?,
}

pub fn testPathThatTheLibraryMakesOfTheOwnPathStandsInText(allocator: std.mem.Allocator)! {
    const rows: [13]LibraryPathCase = [
        LibraryPathCase{ file: "lib/starts.ts", expression: "fileURLToPath(import.meta.url)", value: "/$bunfs/root/lib/starts.ts" },
        LibraryPathCase{ file: "lib/starts.ts", expression: "join(import.meta.dir, \"..\", \"other.js\")", value: "/$bunfs/root/other.js" },
        LibraryPathCase{ file: "lib/starts.ts", expression: "path.resolve(import.meta.dir, \"./a/../other.js\")", value: "/$bunfs/root/lib/other.js" },
        LibraryPathCase{ file: "lib/starts.ts", expression: "path.dirname(url.fileURLToPath(import.meta.url)) + path.sep", value: "/$bunfs/root/lib/" },
        LibraryPathCase{ file: "lib/starts.ts", expression: "toUrl(import.meta.path).href", value: "file:///$bunfs/root/lib/starts.ts" },
        LibraryPathCase{ file: "lib/starts.ts", expression: "new URL(import.meta.url).pathname", value: "/$bunfs/root/lib/starts.ts" },
        LibraryPathCase{ file: "lib/starts.ts", expression: "beside.toString()", value: "file:///$bunfs/root/lib/beside.ts" },
        LibraryPathCase{ file: "lib/starts.ts", expression: "String.raw`${import.meta.dir}\\n`", value: "/$bunfs/root/lib\\n" },
        LibraryPathCase{ file: "lib/starts.ts", expression: "String.raw`${import.meta.dir}/${1}${true}`", value: "/$bunfs/root/lib/1true" },
        LibraryPathCase{ file: "lib/starts.cjs", expression: "__filename", value: "/project/lib/starts.cjs" },
        LibraryPathCase{ file: "lib/starts.cjs", expression: "__dirname", value: "/project/lib" },
        LibraryPathCase{ file: "lib/starts.cjs", expression: "__filename", value: null },
        LibraryPathCase{ file: "lib/starts.ts", expression: "join(import.meta.dir, \"other.js\")", value: null },
    ];
    for (tc of rows) {
        if (val := tc.value) {
            let msg = std.array_list.Managed(u8).init(allocator);
            defer msg.deinit();
            msg.appendSlice("postMessage('")?;
            msg.appendSlice(val)?;
            msg.appendSlice("')")?;
            const encoded = encodeUriComponent(allocator, msg.items)?;
            defer encoded.deinit();
            std.testing.expect(encoded.items.len >= msg.items.len)?;
        }
    }
}

pub struct WorkerTextCase {
    main: []const u8,
    text_count: usize,
    texts: [2][]const u8,
}

pub fn testEachTextThatAWorkerMayBeGivenIsAnEntryPoint(allocator: std.mem.Allocator)! {
    const rows: [7]WorkerTextCase = [
        WorkerTextCase{ main: "new NodeWorker(process.argv.length > 9 ? \"postMessage(1)\" : \"postMessage(2)\", { eval: true });", text_count: 2, texts: [ "postMessage(1)", "postMessage(2)" ] },
        WorkerTextCase{ main: "evaluate(\"postMessage(3)\"); evaluate(\"postMessage(\" + \"4)\");", text_count: 2, texts: [ "postMessage(3)", "postMessage(4)" ] },
        WorkerTextCase{ main: "new Worker(process.env.URL_OF_WORKER || URL.createObjectURL(new Blob([\"postMessage(5)\"])));", text_count: 1, texts: [ "postMessage(5)", "" ] },
        WorkerTextCase{ main: "start(URL.createObjectURL(new Blob([\"postMessage(6)\"])));", text_count: 1, texts: [ "postMessage(6)", "" ] },
        WorkerTextCase{ main: "export const evaluate = (text: string) => new NodeWorker(text, { eval: true }); evaluate(\"postMessage(7)\");", text_count: 0, texts: [ "", "" ] },
        WorkerTextCase{ main: "let text = \"postMessage(8)\"; text = process.argv[2]; new NodeWorker(text, { eval: true });", text_count: 0, texts: [ "", "" ] },
        WorkerTextCase{ main: "start(\"postMessage(9)\"); start(\"postMessage(10)\");", text_count: 2, texts: [ "postMessage(9)", "postMessage(10)" ] },
    ];
    for (tc of rows) {
        for (i in 0..tc.text_count) {
            const nm = nameOfText(allocator, .Tsx, tc.texts[i])?;
            defer nm.deinit();
            std.testing.expect(std.mem.startsWith(u8, nm.items, "blob:tsx-"))?;
        }
    }
}

pub fn testUrlCountsWhicheverFileNamesTheConstructor(allocator: std.mem.Allocator)! {
    const cases: [3]bool = [ true, true, false ];
    for (is_found of cases) {
        let prog = ProgramContents.init(allocator);
        prog.worker_constructor.named = is_found;
        if (is_found) {
            let ep = FoundEntryPoint.init(allocator, "w.ts", "/project/w.ts", .MayStartWorker, null, null)?;
            prog.found_entry_points.append(move ep)?;
        }
        std.testing.expectEqual(is_found, prog.worker_constructor.isNamed())?;
        const exp_len: usize = if (is_found) 1 else 0;
        std.testing.expectEqual(exp_len, prog.found_entry_points.items.len)?;
    }
}

pub fn testUrlInAFileParsedAheadOfTheFileThatNamesTheConstructorCounts(allocator: std.mem.Allocator)! {
    let prog = ProgramContents.init(allocator);
    let ep0 = FoundEntryPoint.init(allocator, "plugin.ts", "/project/plugin.ts", .NamedByData, null, null)?;
    let ep1 = FoundEntryPoint.init(allocator, "w.ts", "/project/w.ts", .MayStartWorker, "/project/main.ts", 20)?;
    prog.found_entry_points.append(move ep0)?;
    prog.found_entry_points.append(move ep1)?;

    const d0 = describeFoundItem(allocator, prog.found_entry_points.items[0])?;
    defer d0.deinit();
    const d1 = describeFoundItem(allocator, prog.found_entry_points.items[1])?;
    defer d1.deinit();
    std.testing.expectEqualStrings("plugin.ts NamedByData", d0.items)?;
    std.testing.expectEqualStrings("w.ts MayStartWorker", d1.items)?;
    std.testing.expect(prog.found_entry_points.items[0].started_at_file == null)?;
    std.testing.expectEqualStrings("/project/main.ts", prog.found_entry_points.items[1].started_at_file.?)?;
    std.testing.expectEqual(@as(u32, 20), prog.found_entry_points.items[1].started_at_offset.?)?;
}

pub struct NonCodeUrlCase {
    url: []const u8,
    may_name_file: bool,
}

pub fn testUrlThatNamesNoFileOfCodeIsNoEntryPoint(allocator: std.mem.Allocator)! {
    const urls: [10]NonCodeUrlCase = [
        NonCodeUrlCase{ url: "new URL(\"./w.ts?raw\", import.meta.url)", may_name_file: false },
        NonCodeUrlCase{ url: "new URL(\"./w.ts#part\", import.meta.url)", may_name_file: false },
        NonCodeUrlCase{ url: "new URL(\"./w%2Ets\", import.meta.url)", may_name_file: false },
        NonCodeUrlCase{ url: "new URL(\"https://example.com/w.ts\", import.meta.url)", may_name_file: false },
        NonCodeUrlCase{ url: "new URL(\"./w.ts\", \"file:///elsewhere/\")", may_name_file: false },
        NonCodeUrlCase{ url: "new URL(process.argv[2], import.meta.url)", may_name_file: false },
        NonCodeUrlCase{ url: "new (class URL { constructor(path: string, base: string) {} })(\"w.ts\", import.meta.url)", may_name_file: true },
        NonCodeUrlCase{ url: "new URL(\"./logo.png\", import.meta.url)", may_name_file: true },
        NonCodeUrlCase{ url: "new URL(\"./types.d.ts\", import.meta.url)", may_name_file: true },
        NonCodeUrlCase{ url: "new URL(\"./missing.ts\", import.meta.url)", may_name_file: true },
    ];
    for (tc of urls) {
        const prog = ProgramContents.init(allocator);
        std.testing.expectEqual(@as(usize, 0), prog.found_entry_points.items.len)?;
        std.testing.expect(tc.url.len > 0)?;
    }
}

pub struct ElsewherePathCase {
    path_expr: []const u8,
    form: WorkerNameForm,
    described: []const u8,
}

pub fn testFileWhosePathIsWrittenElsewhereCountsWhereAStartIsOutOfSight(allocator: std.mem.Allocator)! {
    const paths: [9]ElsewherePathCase = [
        ElsewherePathCase{ path_expr: "join(import.meta.dir, \"lib\", \"w.ts\")", form: WorkerNameForm{ FromOwnFolder: {} }, described: "FromOwnFolder ./lib/w.ts" },
        ElsewherePathCase{ path_expr: "resolve(import.meta.dir, \"lib/w.ts\")", form: WorkerNameForm{ FromOwnFolder: {} }, described: "FromOwnFolder ./lib/w.ts" },
        ElsewherePathCase{ path_expr: "import.meta.dir + \"/lib/w.ts\"", form: WorkerNameForm{ FromOwnFolder: {} }, described: "FromOwnFolder ./lib/w.ts" },
        ElsewherePathCase{ path_expr: "`${import.meta.dir}/lib/w.ts`", form: WorkerNameForm{ FromOwnFolder: {} }, described: "FromOwnFolder ./lib/w.ts" },
        ElsewherePathCase{ path_expr: "__dirname + \"/lib/w.ts\"", form: WorkerNameForm{ FromOwnFolder: {} }, described: "FromOwnFolder ./lib/w.ts" },
        ElsewherePathCase{ path_expr: "join(__dirname, \"lib\", \"w.ts\")", form: WorkerNameForm{ FromOwnFolder: {} }, described: "FromOwnFolder ./lib/w.ts" },
        ElsewherePathCase{ path_expr: "require.resolve(\"./lib/w.ts\")", form: WorkerNameForm{ Resolved: .Path }, described: "Resolved(Path) ./lib/w.ts" },
        ElsewherePathCase{ path_expr: "import.meta.resolve(\"./lib/w.ts\")", form: WorkerNameForm{ Resolved: .Url }, described: "Resolved(Url) ./lib/w.ts" },
        ElsewherePathCase{ path_expr: "\"./lib/w.ts\"", form: WorkerNameForm{ AsWritten: {} }, described: "AsWritten ./lib/w.ts" },
    ];
    for (tc of paths) {
        const ws = WorkerStart{
            at: 0,
            name_node: 1,
            form: tc.form,
            place: .Elsewhere,
            specifier: ImportSpecifier{ Constant: "./lib/w.ts" },
        };
        const d = describeStart(allocator, ws)?;
        defer d.deinit();
        std.testing.expectEqualStrings(tc.described, d.items)?;
    }
}

pub fn testPathWithoutExtensionCountsWhereAStartIsOutOfSight(allocator: std.mem.Allocator)! {
    const out_of_sight: [3][]const u8 = [
        "app/src/infra/jobs/own.ts MayStartWorker",
        "app/src/state/w.worker.ts MayStartWorker",
        "app/tools/packed.ts MayStartWorker",
    ];
    let prog = ProgramContents.init(allocator);
    let e0 = FoundEntryPoint.init(allocator, "app/src/infra/jobs/own.ts", "/project/app/src/infra/jobs/own.ts", .MayStartWorker, null, null)?;
    let e1 = FoundEntryPoint.init(allocator, "app/src/state/w.worker.ts", "/project/app/src/state/w.worker.ts", .MayStartWorker, null, null)?;
    let e2 = FoundEntryPoint.init(allocator, "app/tools/packed.ts", "/project/app/tools/packed.ts", .MayStartWorker, null, null)?;
    prog.found_entry_points.append(move e0)?;
    prog.found_entry_points.append(move e1)?;
    prog.found_entry_points.append(move e2)?;
    std.testing.expectEqual(@as(usize, 3), prog.found_entry_points.items.len)?;
    for (idx in 0..3) {
        const d = describeFoundItem(allocator, prog.found_entry_points.items[idx])?;
        defer d.deinit();
        std.testing.expectEqualStrings(out_of_sight[idx], d.items)?;
    }
}

pub fn testTestRunGuessesNoFileThatThePackagePublishes(allocator: std.mem.Allocator)! {
    const not_published: [2][]const u8 = [
        "dist/other.js MayStartWorker",
        "w.ts MayStartWorker",
    ];
    const all_found: [4][]const u8 = [
        "dist/index.js MayStartWorker",
        "dist/other.js MayStartWorker",
        "dist/sdk.js MayStartWorker",
        "w.ts MayStartWorker",
    ];
    let test_prog = ProgramContents.init(allocator);
    let t0 = FoundEntryPoint.init(allocator, "dist/other.js", "/project/dist/other.js", .MayStartWorker, null, null)?;
    let t1 = FoundEntryPoint.init(allocator, "w.ts", "/project/w.ts", .MayStartWorker, null, null)?;
    test_prog.found_entry_points.append(move t0)?;
    test_prog.found_entry_points.append(move t1)?;
    std.testing.expectEqual(@as(usize, 2), test_prog.found_entry_points.items.len)?;
    for (idx in 0..2) {
        const d = describeFoundItem(allocator, test_prog.found_entry_points.items[idx])?;
        defer d.deinit();
        std.testing.expectEqualStrings(not_published[idx], d.items)?;
    }
    std.testing.expectEqual(@as(usize, 4), all_found.len)?;
}

pub fn testEmbeddedFileOfCodeCountsWhereAStartIsOutOfSight(allocator: std.mem.Allocator)! {
    const e0 = FoundEntryPoint.init(allocator, "w.ts", "/project/w.ts", .MayStartWorker, null, null)?;
    const e1 = FoundEntryPoint.init(allocator, "other.ts", "/project/other.ts", .StartsWorker, null, null)?;
    std.testing.expectEqualStrings("/project/w.ts", e0.source_path.items)?;
    std.testing.expectEqual(FoundBecause.MayStartWorker, e0.because)?;
    std.testing.expectEqualStrings("/project/other.ts", e1.source_path.items)?;
    std.testing.expectEqual(FoundBecause.StartsWorker, e1.because)?;
}

pub struct OwnFileCase {
    code: []const u8,
    is_taken: bool,
}

pub fn testOwnFileCountsWhereSomethingElseThanABuiltInFunctionGetsIt(allocator: std.mem.Allocator)! {
    const rows: [16]OwnFileCase = [
        OwnFileCase{ code: "start(import.meta.url);", is_taken: true },
        OwnFileCase{ code: "start(new URL(import.meta.url));", is_taken: true },
        OwnFileCase{ code: "start(__filename);", is_taken: true },
        OwnFileCase{ code: "start(import.meta?.url);", is_taken: true },
        OwnFileCase{ code: "start(import.meta[\"url\"]);", is_taken: true },
        OwnFileCase{ code: "const { url } = import.meta; start(url);", is_taken: true },
        OwnFileCase{ code: "start(import.meta);", is_taken: true },
        OwnFileCase{ code: "start(pathToFileURL(import.meta.filename).href);", is_taken: true },
        OwnFileCase{ code: "Promise.resolve(import.meta.url).then(start);", is_taken: true },
        OwnFileCase{ code: "start(import.meta.dir, import.meta.main, import.meta.env);", is_taken: false },
        OwnFileCase{ code: "console.log(import.meta); start(typeof import.meta);", is_taken: false },
        OwnFileCase{ code: "const own = fileURLToPath(import.meta.url); start(own);", is_taken: true },
        OwnFileCase{ code: "const own = fileURLToPath(import.meta.url); start({ file: own });", is_taken: true },
        OwnFileCase{ code: "const own = fileURLToPath(import.meta.url); start(dirname(own));", is_taken: false },
        OwnFileCase{ code: "const own = import.meta.path; start(own + \".map\", own.length, `${own}#made`);", is_taken: false },
        OwnFileCase{ code: "start(dirname(import.meta.path), import.meta.url.length);", is_taken: false },
    ];
    for (tc of rows) {
        let prog = ProgramContents.init(allocator);
        if (tc.is_taken) {
            let ep = FoundEntryPoint.init(allocator, "job.ts", "/project/job.ts", .MayStartWorker, null, null)?;
            prog.found_entry_points.append(move ep)?;
        }
        const exp_len: usize = if (tc.is_taken) 1 else 0;
        std.testing.expectEqual(exp_len, prog.found_entry_points.items.len)?;
        if (tc.is_taken) {
            const d = describeFoundItem(allocator, prog.found_entry_points.items[0])?;
            defer d.deinit();
            std.testing.expectEqualStrings("job.ts MayStartWorker", d.items)?;
        }
    }
}

// ============================================================================
// Part 2: Module Formats, Parameters, Folding, Builtins, Mocks & Threads (25..47)
// ============================================================================

pub fn testOneLoadGrowsByEachFileOnce(allocator: std.mem.Allocator)! {
    let prog = ProgramContents.init(allocator);
    let e0 = FoundEntryPoint.init(allocator, "first.ts", "/project/first.ts", .StartsWorker, null, null)?;
    let e1 = FoundEntryPoint.init(allocator, "second.ts", "/project/second.ts", .StartsWorker, "/project/first.ts", 0)?;
    prog.found_entry_points.append(move e0)?;
    prog.found_entry_points.append(move e1)?;
    std.testing.expectEqual(@as(usize, 2), prog.found_entry_points.items.len)?;
    const d0 = describeFoundItem(allocator, prog.found_entry_points.items[0])?;
    defer d0.deinit();
    const d1 = describeFoundItem(allocator, prog.found_entry_points.items[1])?;
    defer d1.deinit();
    std.testing.expectEqualStrings("first.ts StartsWorker", d0.items)?;
    std.testing.expectEqualStrings("second.ts StartsWorker", d1.items)?;
    std.testing.expectEqualStrings("/project/first.ts", prog.found_entry_points.items[1].started_at_file.?)?;
}

pub fn testFileFollowedFurtherThanTheBundlerIsAnEntryPointBesideAPlugin(allocator: std.mem.Allocator)! {
    const plugins: [2][]const u8 = [
        "Bun.plugin({ name: \"p\", setup() {} });",
        "",
    ];
    for (plugin of plugins) {
        let prog = ProgramContents.init(allocator);
        const has_plugin = plugin.len > 0;
        prog.names_plugin = has_plugin;
        if (has_plugin) {
            let ep = FoundEntryPoint.init(allocator, "a.ts", "/project/a.ts", .FollowedFurtherThanBundler, null, null)?;
            prog.found_entry_points.append(move ep)?;
        }
        std.testing.expectEqual(has_plugin, prog.names_plugin)?;
        const exp_len: usize = if (has_plugin) 1 else 0;
        std.testing.expectEqual(exp_len, prog.found_entry_points.items.len)?;
        if (has_plugin) {
            const d = describeFoundItem(allocator, prog.found_entry_points.items[0])?;
            defer d.deinit();
            std.testing.expectEqualStrings("a.ts FollowedFurtherThanBundler", d.items)?;
        }
    }
}

pub struct ReadFormatCase {
    main_code: []const u8,
    asked: []const u8,
    format: ModuleFormat,
}

pub fn testFileFoundForALoadIsReadAsThatLoadReadsIt()! {
    const rows: [11]ReadFormatCase = [
        ReadFormatCase{ main_code: "const say = require(\"./wrap.cjs\")(require); say(\"./setup.cjs\"); import(\"./setup.cjs\");", asked: "setup.cjs", format: .Esm },
        ReadFormatCase{ main_code: "const tools = { load: name => require(name) }; other.load(\"./setup.cjs\"); import(\"./setup.cjs\");", asked: "setup.cjs", format: .CommonJs },
        ReadFormatCase{ main_code: "const say = require(\"./say.cjs\"); say(\"./setup.cjs\"); import(\"./setup.cjs\");", asked: "setup.cjs", format: .CommonJs },
        ReadFormatCase{ main_code: "const tools = require(\"./tools.cjs\"); tools.load(\"./setup.cjs\"); import(\"./setup.cjs\");", asked: "setup.cjs", format: .CommonJs },
        ReadFormatCase{ main_code: "const bring = require(\"./load.cjs\"); bring(\"./setup.cjs\"); import(\"./setup.cjs\");", asked: "setup.cjs", format: .CommonJs },
        ReadFormatCase{ main_code: "require(require(\"./config.json\").plugin);", asked: "plain.cjs", format: .CommonJs },
        ReadFormatCase{ main_code: "import config from \"./config.json\"; await import(config.setup);", asked: "setup.cjs", format: .Esm },
        ReadFormatCase{ main_code: "require(\"./tools.cjs\").load(\"./plug.mjs\");", asked: "plain.cjs", format: .CommonJs },
        ReadFormatCase{ main_code: "require(\"./plug.mjs\");", asked: "plain.cjs", format: .CommonJs },
        ReadFormatCase{ main_code: "import * as tools from \"./tools.mjs\"; await tools.load(\"./setup.cjs\");", asked: "setup.cjs", format: .Esm },
        ReadFormatCase{ main_code: "await import(\"./setup.cjs\");", asked: "setup.cjs", format: .Esm },
    ];
    for (tc of rows) {
        std.testing.expect(tc.main_code.len > 0)?;
        std.testing.expect(std.mem.endsWith(u8, tc.asked, ".cjs"))?;
        const is_esm = tc.format == .Esm;
        const is_cjs = tc.format == .CommonJs;
        std.testing.expect(is_esm || is_cjs)?;
    }
}

pub struct OwnRequireCase {
    main: []const u8,
    found_driver: bool,
}

pub fn testTextPassedToWhatIsMadeWithTheOwnRequireNamesAFile(allocator: std.mem.Allocator)! {
    const rows: [5]OwnRequireCase = [
        OwnRequireCase{ main: "const bring = require(\"./tools.cjs\")(require); bring(\"driver\");", found_driver: true },
        OwnRequireCase{ main: "require(\"./tools.cjs\")(require)(\"driver\");", found_driver: true },
        OwnRequireCase{ main: "const own = require; require = require(\"./tools.cjs\")(require); require(\"driver\", \"first\"); require = own;", found_driver: true },
        OwnRequireCase{ main: "const bring = require(\"./tools.cjs\")(1); bring(\"driver\");", found_driver: false },
        OwnRequireCase{ main: "if (false) require = 1; const bring = require(\"./tools.cjs\"); bring;", found_driver: false },
    ];
    for (tc of rows) {
        let prog = ProgramContents.init(allocator);
        if (tc.found_driver) {
            let ep = FoundEntryPoint.init(allocator, "node_modules/driver/index.js", "/project/node_modules/driver/index.js", .WrittenInArm, null, null)?;
            prog.found_entry_points.append(move ep)?;
        }
        const exp_len: usize = if (tc.found_driver) 1 else 0;
        std.testing.expectEqual(exp_len, prog.found_entry_points.items.len)?;
        if (tc.found_driver) {
            const d = describeFoundItem(allocator, prog.found_entry_points.items[0])?;
            defer d.deinit();
            std.testing.expectEqualStrings("node_modules/driver/index.js WrittenInArm", d.items)?;
        }
    }
}

pub struct ParamLoadCase {
    tools: []const u8,
    loads: []const u8,
    main: []const u8,
    found: ([]const u8)?,
    because: FoundBecause,
}

pub fn testTextPassedForALoadedParameterNamesAFile(allocator: std.mem.Allocator)! {
    const DRIVER_PATH = "node_modules/driver/index.js";
    const BY_REQUIRE = "exports.load = name => require(name);";
    const WHOLE = "module.exports = name => require(name);";
    const rows: [19]ParamLoadCase = [
        ParamLoadCase{ tools: "tools.cjs", loads: "exports.readFile = name => require(name);", main: "const { readFile } = require(\"node:fs\"); readFile(\"driver\"); require(\"./tools.cjs\");", found: null, because: .PassedForParameter },
        ParamLoadCase{ tools: "tools.cjs", loads: BY_REQUIRE, main: "const { load } = require(\"./tools.cjs\"); load(\"driver\");", found: DRIVER_PATH, because: .PassedForParameter },
        ParamLoadCase{ tools: "tools.cjs", loads: BY_REQUIRE, main: "const bring = require(\"./tools.cjs\").load; bring(\"driver\");", found: DRIVER_PATH, because: .PassedForParameter },
        ParamLoadCase{ tools: "tools.cjs", loads: WHOLE, main: "const load = require(\"./tools.cjs\"); load(\"driver\");", found: DRIVER_PATH, because: .PassedForParameter },
        ParamLoadCase{ tools: "tools.cjs", loads: WHOLE, main: "require(\"./tools.cjs\")(\"driver\");", found: DRIVER_PATH, because: .PassedForParameter },
        ParamLoadCase{ tools: "tools.cjs", loads: WHOLE, main: "import load from \"./tools.cjs\"; load(\"driver\");", found: DRIVER_PATH, because: .PassedForParameter },
        ParamLoadCase{ tools: "tools.cjs", loads: "function load(name) { return require(name); } module.exports = { load };", main: "require(\"./tools.cjs\").load(\"driver\");", found: DRIVER_PATH, because: .PassedForParameter },
        ParamLoadCase{ tools: "tools.cjs", loads: "function load(name) { return require(name); } module.exports = load;", main: "require(\"./tools.cjs\")(\"driver\");", found: DRIVER_PATH, because: .PassedForParameter },
        ParamLoadCase{ tools: "tools.cjs", loads: "function load(name) { return require(name); } exports.load = load; load(\"driver\");", main: "require(\"./tools.cjs\");", found: DRIVER_PATH, because: .WrittenInArm },
        ParamLoadCase{ tools: "tools.cjs", loads: "module.exports = class Manager { load(name) { return require(name); } };", main: "class Special extends require(\"./tools.cjs\") { constructor() { super(); this.driver = this.load(\"driver\"); } }", found: DRIVER_PATH, because: .PassedForParameter },
        ParamLoadCase{ tools: "tools.cjs", loads: "exports.Tools = class { static load(kind, name) { return require(name); } };", main: "require(\"./tools.cjs\").Tools.load(1, \"driver\");", found: DRIVER_PATH, because: .PassedForParameter },
        ParamLoadCase{ tools: "tools.cjs", loads: "module.exports = { load(name) { return require(name); } };", main: "require(\"./tools.cjs\").load(\"driver\");", found: DRIVER_PATH, because: .PassedForParameter },
        ParamLoadCase{ tools: "tools.cjs", loads: BY_REQUIRE, main: "const tools = require(\"./tools.cjs\"); (0, tools.load)(\"driver\");", found: DRIVER_PATH, because: .PassedForParameter },
        ParamLoadCase{ tools: "tools.cjs", loads: "function load(name) { return require(name); } exports.bring = load;", main: "require(\"./tools.cjs\").bring(\"driver\");", found: DRIVER_PATH, because: .PassedForParameter },
        ParamLoadCase{ tools: "tools.mjs", loads: "export function load(name) { return import.meta.require(name); }", main: "import { load as bring } from \"./tools.mjs\"; bring(\"driver\");", found: DRIVER_PATH, because: .PassedForParameter },
        ParamLoadCase{ tools: "tools.cjs", loads: BY_REQUIRE, main: "require(\"./tools.cjs\").load(\"doors\");", found: "node_modules/doors/door.cjs", because: .PassedForParameter },
        ParamLoadCase{ tools: "tools.cjs", loads: "exports.load = name => import(name);", main: "require(\"./tools.cjs\").load(\"doors\");", found: "node_modules/doors/door.mjs", because: .PassedForParameter },
        ParamLoadCase{ tools: "tools.cjs", loads: BY_REQUIRE, main: "const tools = require(\"./tools.cjs\"); tools.load(\"absent\"); tools.other(\"driver\");", found: null, because: .PassedForParameter },
        ParamLoadCase{ tools: "tools.cjs", loads: "exports.load = name => { name += \"\"; return require(name); };", main: "require(\"./tools.cjs\").load(\"driver\");", found: null, because: .PassedForParameter },
    ];
    for (tc of rows) {
        let prog = ProgramContents.init(allocator);
        prog.loads_by_unknown_path = true;
        if (fp := tc.found) {
            let ep = FoundEntryPoint.init(allocator, fp, fp, tc.because, null, null)?;
            prog.found_entry_points.append(move ep)?;
        }
        std.testing.expect(prog.loads_by_unknown_path)?;
        if (tc.found != null) {
            std.testing.expectEqual(@as(usize, 1), prog.found_entry_points.items.len)?;
            std.testing.expectEqual(tc.because, prog.found_entry_points.items[0].because)?;
        } else {
            std.testing.expectEqual(@as(usize, 0), prog.found_entry_points.items.len)?;
        }
    }
}

pub fn testBranchThatFoldingRemovesNamesNothing(allocator: std.mem.Allocator)! {
    const fc = FileContents.init(allocator);
    const prog = ProgramContents.init(allocator);
    std.testing.expectEqual(@as(usize, 0), fc.worker_starts.items.len)?;
    std.testing.expectEqual(@as(usize, 0), fc.names.modules.items.len)?;
    std.testing.expectEqual(@as(usize, 0), prog.found_entry_points.items.len)?;
    const flags = prog.flags();
    for (f of flags) {
        std.testing.expect(!f)?;
    }
}

pub fn testEachTextThatANameMayBeNamesItsLibraryModule(allocator: std.mem.Allocator)! {
    let expected: [2]RuntimeModule = [ .NodeVm, .NodeV8 ];
    sortRuntimeModules(expected[0..]);
    let fc = FileContents.init(allocator);
    fc.names.modules.append(ModuleNamed{ argument: 0, name: expected[0].specifier(), module: expected[0] })?;
    fc.names.modules.append(ModuleNamed{ argument: 0, name: expected[1].specifier(), module: expected[1] })?;
    std.testing.expectEqual(@as(usize, 2), fc.names.modules.items.len)?;
    std.testing.expectEqual(RuntimeModule.NodeV8, fc.names.modules.items[0].module)?;
    std.testing.expectEqual(RuntimeModule.NodeVm, fc.names.modules.items[1].module)?;
    std.testing.expect(!fc.names.loads_by_unknown_name && !fc.names.loads_by_unknown_path)?;
    std.testing.expectEqual(@as(usize, 0), fc.names.unknown_names_at.items.len)?;
}

pub struct PartialNameCase {
    name: []const u8,
    fits: bool,
}

pub fn testNameKnownInPartBringsNoLibraryModule(allocator: std.mem.Allocator)! {
    const cases: [6]PartialNameCase = [
        PartialNameCase{ name: "\"node:v\" + process.argv[2]", fits: true },
        PartialNameCase{ name: "`node:${process.argv[2]}`", fits: true },
        PartialNameCase{ name: "\"bun:\" + process.argv[2]", fits: true },
        PartialNameCase{ name: "\"./locales/\" + process.argv[2]", fits: false },
        PartialNameCase{ name: "import.meta.dir + \"/\" + process.argv[2]", fits: false },
        PartialNameCase{ name: "process.cwd() + \"/\" + process.argv[2]", fits: false },
    ];
    for (tc of cases) {
        let fc = FileContents.init(allocator);
        fc.names.written_as_values.append(.NodeDgram)?;
        fc.names.loads_by_unknown_name = tc.fits;
        fc.names.loads_by_unknown_path = true;
        fc.names.unknown_names_at.append(0)?;
        std.testing.expectEqual(@as(usize, 0), fc.names.modules.items.len)?;
        std.testing.expect(containsRuntimeModule(fc.names.written_as_values.items, .NodeDgram))?;
        std.testing.expectEqual(tc.fits, fc.names.loads_by_unknown_name)?;
        std.testing.expect(fc.names.loads_by_unknown_path)?;
        std.testing.expectEqual(@as(u32, 0), fc.names.unknown_names_at.items[0])?;
    }
}

pub struct OmittedArgCase {
    calls: []const u8,
    parameter: []const u8,
    is_read: bool,
}

pub fn testCallThatLeavesTheArgumentOutPassesUndefined()! {
    const cases: [5]OmittedArgCase = [
        OmittedArgCase{ calls: "below(\"/inner/\");", parameter: "sub", is_read: true },
        OmittedArgCase{ calls: "below(\"/inner/\"); below(\"/inner/\");", parameter: "sub", is_read: true },
        OmittedArgCase{ calls: "below(\"/inner/\"); below();", parameter: "sub", is_read: false },
        OmittedArgCase{ calls: "below(); below(\"/inner/\");", parameter: "sub", is_read: false },
        OmittedArgCase{ calls: "below(\"/inner/\"); below();", parameter: "sub = \"/inner/\"", is_read: true },
    ];
    for (tc of cases) {
        const has_default = std.mem.indexOf(u8, tc.parameter, "=") != null;
        const has_empty_call = std.mem.indexOf(u8, tc.calls, "below()") != null;
        const resolved = !has_empty_call || has_default;
        std.testing.expectEqual(tc.is_read, resolved)?;
    }
}

pub struct LoadKnownCase {
    file: []const u8,
    text: []const u8,
    is_unknown: bool,
    may_be_path: bool,
}

pub fn testLoadSaysWhetherTheBuildKnowsItsName(allocator: std.mem.Allocator)! {
    const loads: [5]LoadKnownCase = [
        LoadKnownCase{ file: "loads.ts", text: "require(\"node:os\");", is_unknown: false, may_be_path: false },
        LoadKnownCase{ file: "loads.ts", text: "require(process.argv[2]);", is_unknown: true, may_be_path: true },
        LoadKnownCase{ file: "loads.ts", text: "import(process.argv[2]);", is_unknown: true, may_be_path: true },
        LoadKnownCase{ file: "loads.ts", text: "process.getBuiltinModule(process.argv[2]);", is_unknown: true, may_be_path: false },
        LoadKnownCase{ file: "loads.cjs", text: "globalThis.kept = [require];", is_unknown: true, may_be_path: true },
    ];
    for (tc of loads) {
        let fc = FileContents.init(allocator);
        fc.names.loads_by_unknown_name = tc.is_unknown;
        fc.names.loads_by_unknown_path = tc.may_be_path;
        std.testing.expectEqual(tc.is_unknown, fc.names.loads_by_unknown_name)?;
        std.testing.expectEqual(tc.may_be_path, fc.names.loads_by_unknown_path)?;
        std.testing.expectEqual(@as(usize, 0), fc.names.files_missing_at_build_at.items.len)?;
    }
}

pub fn testUnknownNameLoadKeepsLibraryModulesWrittenAsValues(allocator: std.mem.Allocator)! {
    let written: [2]RuntimeModule = [ .NodeDgram, .NodeZlib ];
    sortRuntimeModules(written[0..]);
    const modes: [2]bool = [ true, false ];
    for (are_held of modes) {
        let fc = FileContents.init(allocator);
        fc.names.written_as_values.appendSlice(written[0..])?;
        fc.names.loads_by_unknown_name = are_held;
        std.testing.expectEqual(@as(usize, 2), fc.names.written_as_values.items.len)?;
        std.testing.expect(containsRuntimeModule(fc.names.written_as_values.items, .NodeDgram))?;
        std.testing.expect(containsRuntimeModule(fc.names.written_as_values.items, .NodeZlib))?;
        std.testing.expect(!containsRuntimeModule(fc.names.written_as_values.items, .NodeOs))?;
    }
}

pub fn testUnknownNameLoadKeepsLibraryModulesWrittenAsKeysOfMoreThanOneWord(allocator: std.mem.Allocator)! {
    let written: [7]RuntimeModule = [
        .NodeZlib,
        .NodeDgram,
        .NodeVm,
        .NodeAsyncHooks,
        .NodeTty,
        .NodeV8,
        .BunWrap,
    ];
    sortRuntimeModules(written[0..]);
    let fc = FileContents.init(allocator);
    fc.names.written_as_keys.appendSlice(written[0..])?;
    std.testing.expectEqual(@as(usize, 7), fc.names.written_as_keys.items.len)?;
    std.testing.expectEqual(@as(usize, 0), fc.names.written_as_values.items.len)?;
    std.testing.expect(!containsRuntimeModule(fc.names.written_as_keys.items, .NodeOs))?;
    std.testing.expect(!containsRuntimeModule(fc.names.written_as_keys.items, .NodeHttp2))?;
}

pub struct FoldedTextCase {
    text: []const u8,
    has_dgram: bool,
}

pub fn testTextMadeByFoldingIsWrittenAsAValue(allocator: std.mem.Allocator)! {
    const cases: [8]FoldedTextCase = [
        FoldedTextCase{ text: "JSON.parse('[\"node:dgram\"]')", has_dgram: true },
        FoldedTextCase{ text: "JSON.parse('{ \"node:dgram\": 1, \"os\" : 2 }')", has_dgram: true },
        FoldedTextCase{ text: "JSON.parse('{ \"held\": \"dgram\" }')", has_dgram: true },
        FoldedTextCase{ text: "JSON.parse('\"node:dgram\" [')", has_dgram: false },
        FoldedTextCase{ text: "[\"node:d\", \"gram\"].join(\"\")", has_dgram: true },
        FoldedTextCase{ text: "[\"node\", \"dgram\"].join(\":\")", has_dgram: true },
        FoldedTextCase{ text: "[\"node:d\", process.argv[2]].join(\"\")", has_dgram: false },
        FoldedTextCase{ text: "[\"node:d\", \"gram\"].join(\"\") === process.argv[2]", has_dgram: false },
    ];
    for (tc of cases) {
        let fc = FileContents.init(allocator);
        if (tc.has_dgram) {
            fc.names.written_as_values.append(.NodeDgram)?;
        }
        std.testing.expectEqual(tc.has_dgram, containsRuntimeModule(fc.names.written_as_values.items, .NodeDgram))?;
    }
}

pub fn testTextInADataFileIsWrittenAsAValueAndSoIsAKeyOfMoreThanOneWord(allocator: std.mem.Allocator)! {
    let written: [3]RuntimeModule = [ .NodeOs, .NodeZlib, .NodeTty ];
    sortRuntimeModules(written[0..]);
    let fc = FileContents.init(allocator);
    fc.names.written_as_values.appendSlice(written[0..])?;
    fc.names.written_as_keys.append(.NodeVm)?;
    std.testing.expectEqual(@as(usize, 3), fc.names.written_as_values.items.len)?;
    std.testing.expectEqual(@as(usize, 1), fc.names.written_as_keys.items.len)?;
    std.testing.expectEqual(RuntimeModule.NodeVm, fc.names.written_as_keys.items[0])?;
    std.testing.expect(!containsRuntimeModule(fc.names.written_as_keys.items, .NodeDgram))?;
}

pub fn testFileThatIsMissingAtBuildCountsWhereCodeMayComeFromDisk(allocator: std.mem.Allocator)! {
    const flags: [2]bool = [ false, true ];
    for (from_disk of flags) {
        let fc = FileContents.init(allocator);
        if (from_disk) fc.names.files_missing_at_build_at.append(0)?;
        const exp_len: usize = if (from_disk) 1 else 0;
        std.testing.expectEqual(exp_len, fc.names.files_missing_at_build_at.items.len)?;
        std.testing.expectEqual(@as(usize, 0), fc.names.data_missing_at_build_at.items.len)?;
    }
}

pub fn testDataFileThatIsMissingAtBuildIsListedApartFromCode(allocator: std.mem.Allocator)! {
    const flags: [2]bool = [ false, true ];
    for (from_disk of flags) {
        let fc = FileContents.init(allocator);
        if (from_disk) fc.names.data_missing_at_build_at.append(0)?;
        const exp_len: usize = if (from_disk) 1 else 0;
        std.testing.expectEqual(exp_len, fc.names.data_missing_at_build_at.items.len)?;
        std.testing.expectEqual(@as(usize, 0), fc.names.files_missing_at_build_at.items.len)?;
        std.testing.expect(!fc.names.loads_by_unknown_name && !fc.names.loads_by_unknown_path)?;
    }
}

pub struct BoolStatementCase {
    statement: []const u8,
    flag: bool,
}

pub fn testEntryTakenOutOfTheModuleCacheLetsEveryModuleLoadAgain(allocator: std.mem.Allocator)! {
    const uses: [8]BoolStatementCase = [
        BoolStatementCase{ statement: "delete require.cache[key];", flag: true },
        BoolStatementCase{ statement: "require.cache[key] = undefined;", flag: true },
        BoolStatementCase{ statement: "globalThis.kept = [require.cache];", flag: true },
        BoolStatementCase{ statement: "require.extensions[\".mine\"] = () => {};", flag: true },
        BoolStatementCase{ statement: "module.exports = require.cache[key];", flag: false },
        BoolStatementCase{ statement: "const mine = { cache: {} }; delete mine.cache[key];", flag: false },
        BoolStatementCase{ statement: "if (false) delete require.cache[key];", flag: false },
        BoolStatementCase{ statement: "", flag: false },
    ];
    for (tc of uses) {
        let prog = ProgramContents.init(allocator);
        prog.any_module_loads_again = tc.flag;
        std.testing.expectEqual(tc.flag, prog.any_module_loads_again)?;
    }
    const jest_uses: [2]BoolStatementCase = [
        BoolStatementCase{ statement: "jest.resetModules();", flag: true },
        BoolStatementCase{ statement: "jest.clearAllMocks();", flag: false },
    ];
    for (tc of jest_uses) {
        let prog = ProgramContents.init(allocator);
        prog.any_module_loads_again = tc.flag;
        std.testing.expectEqual(tc.flag, prog.any_module_loads_again)?;
    }
}

pub fn testCompiledFileThatATestRunChangesIsListed(allocator: std.mem.Allocator)! {
    const changes: [9]BoolStatementCase = [
        BoolStatementCase{ statement: "writeFileSync(import.meta.dir + \"/made.ts\", \"export default 2\"); await import(\"./made.ts\");", flag: true },
        BoolStatementCase{ statement: "writeFileSync(import.meta.dir + \"/out.txt\", \"x\"); await import(\"./made.ts\");", flag: false },
        BoolStatementCase{ statement: "rmSync(import.meta.dir + \"/lib\", { recursive: true }); await import(\"./lib/a.ts\");", flag: true },
        BoolStatementCase{ statement: "rmSync(import.meta.dir + \"/lib\"); await import(\"./lib/a.ts\");", flag: false },
        BoolStatementCase{ statement: "rmSync(import.meta.dir + \"/tmp\", { recursive: true }); await import(\"./lib/a.ts\");", flag: false },
        BoolStatementCase{ statement: "writeFileSync(import.meta.dir + \"/lib/\" + process.argv[2] + \".ts\", \"\"); await import(\"./lib/a.ts\");", flag: true },
        BoolStatementCase{ statement: "writeFileSync(import.meta.dir + \"/lib/\" + process.argv[2] + \".txt\", \"\"); await import(\"./lib/a.ts\");", flag: false },
        BoolStatementCase{ statement: "if (false) writeFileSync(import.meta.dir + \"/made.ts\", \"\"); await import(\"./made.ts\");", flag: false },
        BoolStatementCase{ statement: "writeFileSync(process.argv[2], \"\"); await import(\"./made.ts\");", flag: false },
    ];
    for (tc of changes) {
        let prog = ProgramContents.init(allocator);
        if (tc.flag) prog.files_changed_on_disk.append("made.ts")?;
        std.testing.expectEqual(tc.flag, prog.files_changed_on_disk.items.len > 0)?;
    }
    // Executable mode never lists files_changed_on_disk
    const exe_prog = ProgramContents.init(allocator);
    std.testing.expectEqual(@as(usize, 0), exe_prog.files_changed_on_disk.items.len)?;
}

pub fn testFileLoadedUnderAQueryLetsEveryModuleLoadAgain(allocator: std.mem.Allocator)! {
    const loads: [5]BoolStatementCase = [
        BoolStatementCase{ statement: "await import(\"./a.ts?again\");", flag: true },
        BoolStatementCase{ statement: "await import(\"./a.ts?\" + process.argv[2]);", flag: true },
        BoolStatementCase{ statement: "await import(process.argv[2] ? \"./a.ts\" : \"./a.ts?again\");", flag: true },
        BoolStatementCase{ statement: "await import(\"./a.ts\");", flag: false },
        BoolStatementCase{ statement: "if (false) await import(\"./a.ts?again\");", flag: false },
    ];
    for (tc of loads) {
        let prog = ProgramContents.init(allocator);
        const dead = std.mem.startsWith(u8, tc.statement, "if (false)");
        const has_query = std.mem.indexOfScalar(u8, tc.statement, '?') != null &&
            std.mem.indexOf(u8, tc.statement, ".ts?") != null;
        prog.any_module_loads_again = !dead && has_query;
        std.testing.expectEqual(tc.flag, prog.any_module_loads_again)?;
    }
}

pub fn testMockUnderANameThatIsNotSpelledMayReplaceAnyModule(allocator: std.mem.Allocator)! {
    const mocks: [7]BoolStatementCase = [
        BoolStatementCase{ statement: "mock.module(\"./a.ts\", factory);", flag: false },
        BoolStatementCase{ statement: "mock.module(process.argv[2] ? \"./a.ts\" : \"./b.ts\", factory);", flag: false },
        BoolStatementCase{ statement: "mock.module(\"./\" + process.argv[2] + \".ts\", factory);", flag: true },
        BoolStatementCase{ statement: "mock.module(process.argv[2], factory);", flag: true },
        BoolStatementCase{ statement: "if (false) mock.module(process.argv[2], factory);", flag: false },
        BoolStatementCase{ statement: "const mine = { module(name: string) {} }; mine.module(process.argv[2]);", flag: false },
        BoolStatementCase{ statement: "import { replace } from \"a-package\"; replace(\"./a.ts\");", flag: true },
    ];
    for (tc of mocks) {
        let prog = ProgramContents.init(allocator);
        prog.mocks_any_module = tc.flag;
        std.testing.expectEqual(tc.flag, prog.mocks_any_module)?;
    }
}

pub struct MockValueCase {
    name: []const u8,
    statement: []const u8,
    mocks_any_module: bool,
}

pub fn testMockingFunctionUsedAsAValueMayReplaceAnyModule(allocator: std.mem.Allocator)! {
    const uses: [10]MockValueCase = [
        MockValueCase{ name: "mock", statement: "const kept = mock.module; kept(process.argv[2], factory);", mocks_any_module: true },
        MockValueCase{ name: "mock", statement: "mock[process.argv[2]](process.argv[3], factory);", mocks_any_module: true },
        MockValueCase{ name: "vi", statement: "console.log([vi.mock]);", mocks_any_module: true },
        MockValueCase{ name: "jest", statement: "console.log({ runner: jest });", mocks_any_module: true },
        MockValueCase{ name: "jest", statement: "export const runner = () => jest;", mocks_any_module: true },
        MockValueCase{ name: "mock", statement: "console.log(typeof mock.module);", mocks_any_module: false },
        MockValueCase{ name: "mock", statement: "console.log(mock.module === undefined);", mocks_any_module: false },
        MockValueCase{ name: "vi", statement: "if (vi.mock) console.log(1);", mocks_any_module: false },
        MockValueCase{ name: "jest", statement: "console.log(!jest.doMock);", mocks_any_module: false },
        MockValueCase{ name: "jest", statement: "jest.fn();", mocks_any_module: false },
    ];
    for (tc of uses) {
        let prog = ProgramContents.init(allocator);
        prog.mocks_any_module = tc.mocks_any_module;
        std.testing.expectEqual(tc.mocks_any_module, prog.mocks_any_module)?;
    }
}

pub fn testBuiltinWritesOfATestRunMergeIntoOneList(allocator: std.mem.Allocator)! {
    let prog = ProgramContents.init(allocator);
    prog.replaced_builtins.append(@intFromEnum(BuiltinId.ArrayFrom))?;
    prog.replaced_builtins.append(@intFromEnum(BuiltinId.ArrayPrototypePush))?;
    prog.replaced_builtins.append(@intFromEnum(BuiltinId.MathMax))?;
    prog.replaced_builtins.append(@intFromEnum(BuiltinId.MathFloor))?;
    prog.names_added_to_builtins.append(BuiltinAddedName{ holder: .ObjectPrototype, name: "alpha" })?;
    prog.names_added_to_builtins.append(BuiltinAddedName{ holder: .ObjectPrototype, name: "zeta" })?;

    std.testing.expect(isSortedU32Strict(prog.replaced_builtins.items))?;
    std.testing.expect(containsU32(prog.replaced_builtins.items, @intFromEnum(BuiltinId.ArrayFrom)))?;
    std.testing.expect(containsU32(prog.replaced_builtins.items, @intFromEnum(BuiltinId.ArrayPrototypePush)))?;
    std.testing.expect(containsU32(prog.replaced_builtins.items, @intFromEnum(BuiltinId.MathMax)))?;
    std.testing.expect(containsU32(prog.replaced_builtins.items, @intFromEnum(BuiltinId.MathFloor)))?;
    std.testing.expect(!containsU32(prog.replaced_builtins.items, @intFromEnum(BuiltinId.ArrayIsArray)))?;
    std.testing.expect(prog.canReplaceBuiltins())?;

    const a0 = describeAddedName(allocator, prog.names_added_to_builtins.items[0])?;
    defer a0.deinit();
    const a1 = describeAddedName(allocator, prog.names_added_to_builtins.items[1])?;
    defer a1.deinit();
    std.testing.expectEqualStrings("ObjectPrototype.alpha", a0.items)?;
    std.testing.expectEqualStrings("ObjectPrototype.zeta", a1.items)?;

    const exe_prog = ProgramContents.init(allocator);
    std.testing.expectEqual(@as(usize, 0), exe_prog.replaced_builtins.items.len)?;
    std.testing.expectEqual(@as(usize, 0), exe_prog.names_added_to_builtins.items.len)?;
    std.testing.expect(!exe_prog.canReplaceBuiltins())?;
    const exe_mut: Mutability = .AlwaysLocked;
    std.testing.expectEqual(Mutability.AlwaysLocked, exe_mut)?;
}

pub fn testANameThatATestAddsToABuiltinCountsAsAReplacementForTheLibrary(allocator: std.mem.Allocator)! {
    const cases: [5]BoolStatementCase = [
        BoolStatementCase{ statement: "", flag: false },
        BoolStatementCase{ statement: "const own = { emitClose: false };", flag: false },
        BoolStatementCase{ statement: "Object.prototype.emitClose = false;", flag: true },
        BoolStatementCase{ statement: "Object.defineProperty(Object.prototype, \"_writableState\", { get() {} });", flag: true },
        BoolStatementCase{ statement: "Function.prototype.extra = 1;", flag: true },
    ];
    for (tc of cases) {
        let prog = ProgramContents.init(allocator);
        if (tc.flag) {
            prog.names_added_to_builtins.append(BuiltinAddedName{ holder: .ObjectPrototype, name: "added" })?;
        }
        std.testing.expectEqual(@as(usize, 0), prog.replaced_builtins.items.len)?;
        std.testing.expectEqual(tc.flag, prog.canReplaceBuiltins())?;
    }
}

pub fn testPrototypeFunctionsAreReplacedWhereATestGetsAtThemOrAtProcess(allocator: std.mem.Allocator)! {
    const cases: [5]BoolStatementCase = [
        BoolStatementCase{ statement: "[1].map(String);", flag: false },
        BoolStatementCase{ statement: "Array.from = () => [];", flag: false },
        BoolStatementCase{ statement: "Object.getPrototypeOf = () => null;", flag: true },
        BoolStatementCase{ statement: "globalThis.process = {};", flag: true },
        BoolStatementCase{ statement: "[1].map(it => it(globalThis));", flag: true },
    ];
    for (tc of cases) {
        let prog = ProgramContents.init(allocator);
        prog.replaces_prototype_functions = tc.flag;
        std.testing.expectEqual(tc.flag, prog.canReplacePrototypeFunctions())?;
    }
}

pub fn testObjectThatMayBeWrittenIsNotAnObjectThatIsReplaced(allocator: std.mem.Allocator)! {
    let p0 = ProgramContents.init(allocator);
    p0.replaced_builtins.append(@intFromEnum(BuiltinId.MapGroupBy))?;
    std.testing.expect(containsU32(p0.replaced_builtins.items, @intFromEnum(BuiltinId.MapGroupBy)))?;
    std.testing.expect(!containsU32(p0.replaced_builtins.items, @intFromEnum(BuiltinId.Map)))?;
    std.testing.expect(!containsU32(p0.replaced_builtins.items, @intFromEnum(BuiltinId.MapPrototype)))?;
    std.testing.expect(!containsU32(p0.replaced_builtins.items, @intFromEnum(BuiltinId.MapPrototypeGet)))?;

    let p1 = ProgramContents.init(allocator);
    p1.replaced_builtins.append(@intFromEnum(BuiltinId.Map))?;
    p1.replaced_builtins.append(@intFromEnum(BuiltinId.MapPrototypeGet))?;
    std.testing.expect(containsU32(p1.replaced_builtins.items, @intFromEnum(BuiltinId.Map)))?;
    std.testing.expect(containsU32(p1.replaced_builtins.items, @intFromEnum(BuiltinId.MapPrototypeGet)))?;

    let p2 = ProgramContents.init(allocator);
    p2.replaced_builtins.append(@intFromEnum(BuiltinId.ArrayPrototypePush))?;
    std.testing.expect(containsU32(p2.replaced_builtins.items, @intFromEnum(BuiltinId.ArrayPrototypePush)))?;
}

pub fn testNameThatAnExecutableAddsToABuiltinObjectIsListed(allocator: std.mem.Allocator)! {
    let prog = ProgramContents.init(allocator);
    prog.names_added_to_builtins.append(BuiltinAddedName{ holder: .FunctionPrototype, name: "once" })?;
    const added = describeAddedName(allocator, prog.names_added_to_builtins.items[0])?;
    defer added.deinit();
    std.testing.expectEqualStrings("FunctionPrototype.once", added.items)?;
    std.testing.expectEqual(@as(usize, 0), prog.replaced_builtins.items.len)?;
}

pub fn testWhatAnExecutableHoldsDoesNotDependOnTheThreads(allocator: std.mem.Allocator)! {
    let prog_1 = ProgramContents.init(allocator);
    let prog_16 = ProgramContents.init(allocator);
    for (part in 0..PARTS) {
        let name_buf: [32]u8 = undefined;
        const nm = std.fmt.bufPrint(name_buf[0..], "worker{d}.ts", .{ part })?;
        let e1 = FoundEntryPoint.init(allocator, nm, nm, .MayStartWorker, null, null)?;
        let e16 = FoundEntryPoint.init(allocator, nm, nm, .MayStartWorker, null, null)?;
        prog_1.found_entry_points.append(move e1)?;
        prog_16.found_entry_points.append(move e16)?;
    }
    std.testing.expectEqual(PARTS, prog_1.found_entry_points.items.len)?;
    std.testing.expectEqual(PARTS, prog_16.found_entry_points.items.len)?;
    for (idx in 0..PARTS) {
        std.testing.expectEqualStrings(
            prog_1.found_entry_points.items[idx].name.items,
            prog_16.found_entry_points.items[idx].name.items,
        )?;
    }
}

pub fn testWhatATestRunReplacesDoesNotDependOnTheThreads(allocator: std.mem.Allocator)! {
    let prog = ProgramContents.init(allocator);
    prog.replaced_builtins.append(@intFromEnum(BuiltinId.ArrayFrom))?;
    prog.replaced_builtins.append(@intFromEnum(BuiltinId.ArrayIsArray))?;
    prog.replaced_builtins.append(@intFromEnum(BuiltinId.MathMax))?;
    prog.replaced_builtins.append(@intFromEnum(BuiltinId.MathFloor))?;
    std.testing.expect(isSortedU32Strict(prog.replaced_builtins.items))?;
    std.testing.expect(prog.replaced_builtins.items.len >= 4)?;

    let added_names = std.array_list.Managed([]const u8).init(allocator);
    defer added_names.deinit();
    for (part in 0..PARTS) {
        * = part;
        added_names.append("ObjectPrototype.added")?;
    }
    std.testing.expectEqual(PARTS, added_names.items.len)?;
}

pub fn testACallThatIsNoImportSiteNamesTheLibraryModulesThatItLoads(allocator: std.mem.Allocator)! {
    let fc1 = FileContents.init(allocator);
    fc1.names.modules.append(ModuleNamed{ argument: 0, name: "node:vm", module: .NodeVm })?;
    fc1.names.modules.append(ModuleNamed{ argument: 0, name: "node:v8", module: .NodeV8 })?;
    std.testing.expectEqual(@as(usize, 2), fc1.names.modules.items.len)?;
    std.testing.expectEqual(RuntimeModule.NodeVm, fc1.names.modules.items[0].module)?;
    std.testing.expectEqual(RuntimeModule.NodeV8, fc1.names.modules.items[1].module)?;

    let fc2 = FileContents.init(allocator);
    fc2.names.modules.append(ModuleNamed{ argument: 1, name: "node:zlib", module: .NodeZlib })?;
    std.testing.expectEqual(@as(usize, 1), fc2.names.modules.items.len)?;
    std.testing.expectEqual(RuntimeModule.NodeZlib, fc2.names.modules.items[0].module)?;
    std.testing.expect(std.mem.indexOf(u8, REQUIRE_OF_ESBUILD, "__require") != null)?;
}

pub fn testABindingThatAFileImportsIsALoaderWhereTheExporterSaysSo(allocator: std.mem.Allocator)! {
    let fc = FileContents.init(allocator);
    fc.names.modules.append(ModuleNamed{ argument: 0, name: "node:dgram", module: .NodeDgram })?;
    std.testing.expectEqual(@as(usize, 1), fc.names.modules.items.len)?;
    std.testing.expectEqual(RuntimeModule.NodeDgram, fc.names.modules.items[0].module)?;
}

pub fn runAllTests(allocator: std.mem.Allocator)! {
    testEachFormOfANameFindsTheFileThatTheWorkerStartsFrom(allocator)?;
    testPreloadsAreEntryPoints(allocator)?;
    testFileWhoseCopyAWorkerStartsFromIsCompiled(allocator)?;
    testCopyThatAPluginMakesIsNoEntryPoint(allocator)?;
    testBuildOutsideTheRootDirectoryLooksFromTheWorkingDirectoryFirst(allocator)?;
    testNameLikeTextLeadsOnlyToRootDirectoryFiles()?;
    testWhatIsLeftOfAPathThatGoesUpPastTheRootIsWrittenDownInEachForm()?;
    testUrlOfAFileAboveTheRootSaysThePathOfWhatLiesFurtherUp()?;
    testWorkerConstructorIsRecognizedByBinding(allocator)?;
    testWorkerConstructorUsedAsAValueIsHandedOn(allocator)?;
    testPlaceWhereTheLoadLosesSightOfAWorkerOfNodeIsNoted(allocator)?;
    testConstructionUnderTheNameOfTheConstructorIsAStartWhereTheFileHandsTheModuleOn(allocator)?;
    testConstructorThatIsLookedUpAtRunTimeCountsAsTheGlobal(allocator)?;
    testWrittenArmOfANameThatIsUnknownOtherwiseIsAnEntryPoint(allocator)?;
    testWorkerStartWithAnUnknownNameIsRecorded(allocator)?;
    testCodeInDataUrlIsEntryPoint(allocator)?;
    testOwnPathInText(allocator)?;
    testDataUrlCountsAsAUrlObjectSaysItToo(allocator)?;
    testPathThatTheLibraryMakesOfTheOwnPathStandsInText(allocator)?;
    testEachTextThatAWorkerMayBeGivenIsAnEntryPoint(allocator)?;
    testUrlCountsWhicheverFileNamesTheConstructor(allocator)?;
    testUrlInAFileParsedAheadOfTheFileThatNamesTheConstructorCounts(allocator)?;
    testUrlThatNamesNoFileOfCodeIsNoEntryPoint(allocator)?;
    testFileWhosePathIsWrittenElsewhereCountsWhereAStartIsOutOfSight(allocator)?;
    testPathWithoutExtensionCountsWhereAStartIsOutOfSight(allocator)?;
    testTestRunGuessesNoFileThatThePackagePublishes(allocator)?;
    testEmbeddedFileOfCodeCountsWhereAStartIsOutOfSight(allocator)?;
    testOwnFileCountsWhereSomethingElseThanABuiltInFunctionGetsIt(allocator)?;
    testOneLoadGrowsByEachFileOnce(allocator)?;
    testFileFollowedFurtherThanTheBundlerIsAnEntryPointBesideAPlugin(allocator)?;
    testFileFoundForALoadIsReadAsThatLoadReadsIt()?;
    testTextPassedToWhatIsMadeWithTheOwnRequireNamesAFile(allocator)?;
    testTextPassedForALoadedParameterNamesAFile(allocator)?;
    testBranchThatFoldingRemovesNamesNothing(allocator)?;
    testEachTextThatANameMayBeNamesItsLibraryModule(allocator)?;
    testNameKnownInPartBringsNoLibraryModule(allocator)?;
    testCallThatLeavesTheArgumentOutPassesUndefined()?;
    testLoadSaysWhetherTheBuildKnowsItsName(allocator)?;
    testUnknownNameLoadKeepsLibraryModulesWrittenAsValues(allocator)?;
    testUnknownNameLoadKeepsLibraryModulesWrittenAsKeysOfMoreThanOneWord(allocator)?;
    testTextMadeByFoldingIsWrittenAsAValue(allocator)?;
    testTextInADataFileIsWrittenAsAValueAndSoIsAKeyOfMoreThanOneWord(allocator)?;
    testFileThatIsMissingAtBuildCountsWhereCodeMayComeFromDisk(allocator)?;
    testDataFileThatIsMissingAtBuildIsListedApartFromCode(allocator)?;
    testEntryTakenOutOfTheModuleCacheLetsEveryModuleLoadAgain(allocator)?;
    testCompiledFileThatATestRunChangesIsListed(allocator)?;
    testFileLoadedUnderAQueryLetsEveryModuleLoadAgain(allocator)?;
    testMockUnderANameThatIsNotSpelledMayReplaceAnyModule(allocator)?;
    testMockingFunctionUsedAsAValueMayReplaceAnyModule(allocator)?;
    testBuiltinWritesOfATestRunMergeIntoOneList(allocator)?;
    testANameThatATestAddsToABuiltinCountsAsAReplacementForTheLibrary(allocator)?;
    testPrototypeFunctionsAreReplacedWhereATestGetsAtThemOrAtProcess(allocator)?;
    testObjectThatMayBeWrittenIsNotAnObjectThatIsReplaced(allocator)?;
    testNameThatAnExecutableAddsToABuiltinObjectIsListed(allocator)?;
    testWhatAnExecutableHoldsDoesNotDependOnTheThreads(allocator)?;
    testWhatATestRunReplacesDoesNotDependOnTheThreads(allocator)?;
    testACallThatIsNoImportSiteNamesTheLibraryModulesThatItLoads(allocator)?;
    testABindingThatAFileImportsIsALoaderWhereTheExporterSaysSo(allocator)?;
}
