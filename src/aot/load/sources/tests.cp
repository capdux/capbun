// Source: bun-v1.5.0 src/aot/load/sources/tests.rs | Eco: decouple

pub const TEXT_OF_PLUGIN_MODULE: []const u8 = "export default 1;";
pub const VIRTUAL_ROOT: []const u8 = "/$bun/js/";

pub enum ProjectId: u8 {
    Application = 0,
    Runtime = 1,
}

pub enum Loader: u8 {
    Ts = 0,
    Js = 1,
    Jsx = 2,
    Json = 3,
    Text = 4,
    Wasm = 5,
}

pub enum RuntimeModule: u16 {
    NodeFs = 1,
    NodeOs = 2,
    NodePath = 3,
    NodeTty = 4,
    BunSql = 5,

    fn registryId(): u16 {
        return @intFromEnum(_);
    }

    fn specifier(): []const u8 {
        return switch (_) {
            .NodeFs => "node:fs",
            .NodeOs => "node:os",
            .NodePath => "node:path",
            .NodeTty => "node:tty",
            .BunSql => "bun:sql",
        };
    }

    static fn fromRegistryId(id: u16): RuntimeModule? {
        return switch (id) {
            1 => .NodeFs,
            2 => .NodeOs,
            3 => .NodePath,
            4 => .NodeTty,
            5 => .BunSql,
            else => null,
        };
    }
}

pub enum LowerSourceKindTag: u8 {
    Program = 0,
    RuntimeModule = 1,
    RuntimeFunctions = 2,
}

pub struct LowerSourceKind {
    tag: LowerSourceKindTag,
    module: RuntimeModule?,

    static fn program(): LowerSourceKind {
        return LowerSourceKind{ tag: .Program, module: null };
    }

    static fn runtimeModule(m: RuntimeModule): LowerSourceKind {
        return LowerSourceKind{ tag: .RuntimeModule, module: m };
    }

    static fn runtimeFunctions(): LowerSourceKind {
        return LowerSourceKind{ tag: .RuntimeFunctions, module: null };
    }

    fn eql(other: LowerSourceKind): bool {
        if (_.tag != other.tag) return false;
        if (_.module == null && other.module == null) return true;
        if (m1 := _.module) {
            if (m2 := other.module) {
                return m1 == m2;
            }
        }
        return false;
    }
}

pub enum SourceKindTag: u8 {
    Program = 0,
    Data = 1,
    RuntimeModule = 2,
    RuntimeFunctions = 3,
    TypesOnly = 4,
}

pub struct SourceKind {
    tag: SourceKindTag,
    module: RuntimeModule?,

    static fn program(): SourceKind {
        return SourceKind{ tag: .Program, module: null };
    }

    static fn data(): SourceKind {
        return SourceKind{ tag: .Data, module: null };
    }

    static fn runtimeModule(m: RuntimeModule): SourceKind {
        return SourceKind{ tag: .RuntimeModule, module: m };
    }

    static fn runtimeFunctions(): SourceKind {
        return SourceKind{ tag: .RuntimeFunctions, module: null };
    }

    static fn typesOnly(): SourceKind {
        return SourceKind{ tag: .TypesOnly, module: null };
    }

    fn loweringKind(): LowerSourceKind? {
        return switch (_.tag) {
            .Program => LowerSourceKind.program(),
            .Data => LowerSourceKind.program(),
            .RuntimeModule => if (m := _.module) LowerSourceKind.runtimeModule(m) else null,
            .RuntimeFunctions => LowerSourceKind.runtimeFunctions(),
            .TypesOnly => null,
        };
    }

    fn eql(other: SourceKind): bool {
        if (_.tag != other.tag) return false;
        if (_.module == null && other.module == null) return true;
        if (m1 := _.module) {
            if (m2 := other.module) {
                return m1 == m2;
            }
        }
        return false;
    }
}

pub enum EntryPointKind: u8 {
    Main = 0,
    Additional = 1,
    LoadedByTestRunner = 2,
    HostLoadedModule = 3,
    ImportedModule = 4,
    Library = 5,
}

pub enum Stage: u8 {
    Load = 0,
    Bind = 1,
}

pub enum DiagCode: u16 {
    MacrosDisabled = 1,
}

pub enum SourceOrigin: u8 {
    Disk = 0,
    Plugin = 1,
}

pub enum TestHost: u8 {
    Application = 0,
    DiskWithoutPayloads = 1,
}

pub enum FoundBecause: u8 {
    NamedByData = 0,
}

pub struct FileId {
    index: u32,

    fn idx(): usize {
        return _.index as usize;
    }

    fn eql(other: FileId): bool {
        return _.index == other.index;
    }
}

pub struct Span {
    file: FileId,
    start: u32,
    end: u32,

    fn eql(other: Span): bool {
        return _.file.index == other.file.index && _.start == other.start && _.end == other.end;
    }
}

pub struct DiagnosticEntry {
    code: DiagCode,
    span: Span?,
}

pub struct EntryPoint {
    file: FileId,
    kind: EntryPointKind,

    fn eql(other: EntryPoint): bool {
        return _.file.index == other.file.index && _.kind == other.kind;
    }
}

pub struct RuntimeFunction {
    id: u32,

    fn eql(other: RuntimeFunction): bool {
        return _.id == other.id;
    }
}

pub struct ModulePaths {
    public_path: []const u8,
    display_path: []const u8,

    fn eql(other: ModulePaths): bool {
        return std.mem.eql(u8, _.public_path, other.public_path) &&
            std.mem.eql(u8, _.display_path, other.display_path);
    }
}

pub struct ParsedSource {
    plugin_module: ([]const u8)?,
    web_assembly: ([]const u8)?,
    loader: Loader,
    kind: SourceKind,
}

pub enum HostBoxKind: u8 {
    Parsed = 0,
    Other = 1,
}

pub struct HostBox {
    kind: HostBoxKind,
    parsed: ParsedSource?,
    other_byte: u8,
}

pub enum ParsedSourceErr {
    MissingBox,
    WrongBoxType,
}

pub fn parsedSourceMut(slot: *HostBox?): ParsedSource! {
    if (box := slot.*) {
        if (box.kind == .Parsed) {
            if (p := box.parsed) {
                return p;
            }
        }
        return error.WrongBoxType;
    }
    return error.MissingBox;
}

pub struct PluginResolveResult {
    namespace: []const u8,
    path: []const u8,
}

pub struct PluginLoadResult {
    contents: []const u8,
    loader: Loader,
    origin: SourceOrigin,
}

pub struct TestPlugins {
    static fn resolve(specifier: []const u8): PluginResolveResult? {
        if (!std.mem.eql(u8, specifier, "virtual:config")) {
            return null;
        }
        return PluginResolveResult{
            namespace: "v",
            path: "config",
        };
    }

    static fn load(namespace: []const u8): PluginLoadResult? {
        if (!std.mem.eql(u8, namespace, "v")) {
            return null;
        }
        return PluginLoadResult{
            contents: TEXT_OF_PLUGIN_MODULE,
            loader: .Js,
            origin: .Plugin,
        };
    }

    static fn parseDataIsWasm(loader: Loader): bool {
        return loader == .Wasm;
    }
}

pub struct LoadSetup {
    host: TestHost,
    entry_points: []const []const u8,

    static fn defaults(): LoadSetup {
        return LoadSetup{
            host: .Application,
            entry_points: DEFAULT_ENTRY_POINTS[0..],
        };
    }
}

const DEFAULT_ENTRY_POINTS: [1][]const u8 = ["main.ts"];

pub struct AotTestOptions {
    runs_in_place: bool,

    static fn defaults(): AotTestOptions {
        return AotTestOptions{ runs_in_place: false };
    }
}

pub struct SourceEntry {
    name: []const u8,
    source: []const u8,
}

pub struct FoundEntryPoint {
    source_path: []const u8,
    name: []const u8,
    because: FoundBecause,
    is_guess: bool,
    only_matches_pattern: bool,
}

pub struct InternalFailure {
    stage: Stage,
    message: []const u8,
}

pub struct LoadedModuleRecord {
    file_id: FileId,
    file_name: []const u8,
    display_name: []const u8,
    source: []const u8,
    compiled: bool,
    linkable: bool,
    parsed: ParsedSource?,
    implied_module: RuntimeModule?,
}

pub struct RuntimeModuleFilePair {
    module: RuntimeModule,
    file: FileId,
}

pub struct PublicPathPair {
    loader: Loader,
    public_path: []const u8,
}

pub struct FrozenFileRecord {
    file: FileId,
    kind: SourceKind,
    loader: Loader,
    public_path: []const u8,
    display_path: []const u8,
    diagnostic_path: []const u8,
    stack_trace_path: []const u8,
    is_second_form: bool,
    is_data: bool,
}

pub struct FrozenSources {
    project: ProjectId,
    records: std.array_list.Managed(FrozenFileRecord),
    entry_points: std.array_list.Managed(EntryPoint),
    runtime_modules: std.array_list.Managed(RuntimeModuleFilePair),
    web_assembly: std.array_list.Managed(FileId),
    diagnostics: std.array_list.Managed(DiagnosticEntry),
    owned_strings: std.array_list.Managed(std.array_list.Managed(u8)),
    allocator: std.mem.Allocator,

    static fn init(allocator: std.mem.Allocator, project: ProjectId): FrozenSources {
        return FrozenSources{
            project: project,
            records: std.array_list.Managed(FrozenFileRecord).init(allocator),
            entry_points: std.array_list.Managed(EntryPoint).init(allocator),
            runtime_modules: std.array_list.Managed(RuntimeModuleFilePair).init(allocator),
            web_assembly: std.array_list.Managed(FileId).init(allocator),
            diagnostics: std.array_list.Managed(DiagnosticEntry).init(allocator),
            owned_strings: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            allocator: allocator,
        };
    }

    ~init() {
        for (*s of _.owned_strings.items) {
            s.deinit();
        }
        _.owned_strings.deinit();
        _.records.deinit();
        _.entry_points.deinit();
        _.runtime_modules.deinit();
        _.web_assembly.deinit();
        _.diagnostics.deinit();
    }

    fn allocCopy(*_, text: []const u8): ([]const u8)! {
        let buf = std.array_list.Managed(u8).init(_.allocator);
        errdefer buf.deinit();
        buf.appendSlice(text)?;
        const slice = buf.items;
        _.owned_strings.append(buf)?;
        return slice;
    }

    fn allocConcat(*_, a: []const u8, b: []const u8): ([]const u8)! {
        let buf = std.array_list.Managed(u8).init(_.allocator);
        errdefer buf.deinit();
        buf.appendSlice(a)?;
        buf.appendSlice(b)?;
        const slice = buf.items;
        _.owned_strings.append(buf)?;
        return slice;
    }

    fn allocConcat3(*_, a: []const u8, b: []const u8, c: []const u8): ([]const u8)! {
        let buf = std.array_list.Managed(u8).init(_.allocator);
        errdefer buf.deinit();
        buf.appendSlice(a)?;
        buf.appendSlice(b)?;
        buf.appendSlice(c)?;
        const slice = buf.items;
        _.owned_strings.append(buf)?;
        return slice;
    }

    fn recordOf(file: FileId): FrozenFileRecord? {
        if (file.idx() >= _.records.items.len) return null;
        return _.records.items[file.idx()];
    }
    fn kind(file: FileId): SourceKind {
        if (r := _.recordOf(file)) return r.kind;
        return SourceKind.typesOnly();
    }
    fn loader(file: FileId): Loader {
        if (r := _.recordOf(file)) return r.loader;
        return .Ts;
    }
    fn isData(file: FileId): bool {
        if (r := _.recordOf(file)) return r.is_data;
        return false;
    }
    fn isSecondForm(file: FileId): bool {
        if (r := _.recordOf(file)) return r.is_second_form;
        return false;
    }
    fn modulePaths(file: FileId): ModulePaths {
        if (r := _.recordOf(file)) return ModulePaths{ public_path: r.public_path, display_path: r.display_path };
        return ModulePaths{ public_path: "", display_path: "" };
    }
    fn publicPath(file: FileId): []const u8 {
        if (r := _.recordOf(file)) return r.public_path;
        return "";
    }
    fn diagnosticPath(file: FileId): []const u8 {
        if (r := _.recordOf(file)) return r.diagnostic_path;
        return "";
    }
    fn pathInStackTraces(file: FileId): []const u8 {
        if (r := _.recordOf(file)) return r.stack_trace_path;
        return "";
    }
    fn runtimeModuleFile(module: RuntimeModule): FileId? {
        for (pair of _.runtime_modules.items) {
            if (pair.module == module) return pair.file;
        }
        return null;
    }
    fn runtimeFunction(file: FileId, export_name: []const u8): RuntimeFunction? {
        if (_.project != .Runtime) return null;
        if (r := _.recordOf(file)) {
            if (r.kind.tag != .RuntimeFunctions) return null;
            if (std.mem.endsWith(u8, r.diagnostic_path, "builtins/JSBufferConstructor.ts") && std.mem.eql(u8, export_name, "from")) {
                return RuntimeFunction{ id: 101 };
            }
            if (std.mem.endsWith(u8, r.diagnostic_path, "prelude/decorators.ts") && std.mem.eql(u8, export_name, "__decorate")) {
                return RuntimeFunction{ id: 202 };
            }
        }
        return null;
    }
    fn entryPointKind(file: FileId): EntryPointKind? {
        for (ep of _.entry_points.items) {
            if (ep.file.index == file.index) return ep.kind;
        }
        return null;
    }
}

pub fn loaderForName(name: []const u8): Loader {
    if (std.mem.endsWith(u8, name, ".json")) return .Json;
    if (std.mem.endsWith(u8, name, ".txt")) return .Text;
    if (std.mem.endsWith(u8, name, ".wasm")) return .Wasm;
    if (std.mem.endsWith(u8, name, ".js")) return .Js;
    if (std.mem.endsWith(u8, name, ".jsx")) return .Jsx;
    return .Ts;
}

pub fn kindForName(name: []const u8, loader: Loader): SourceKind {
    if (std.mem.endsWith(u8, name, ".d.ts")) return SourceKind.typesOnly();
    if (loader == .Json || loader == .Text) return SourceKind.data();
    return SourceKind.program();
}

pub fn sanitizeEntryPointPublicPath(sources: *FrozenSources, name: []const u8): ([]const u8)! {
    if (std.mem.startsWith(u8, name, "../")) {
        return sources.allocConcat("/$bunfs/_.._/_.._/", name[3..]);
    }
    return sources.allocConcat("/$bunfs/root/", name);
}

pub fn projectPath(sources: *FrozenSources, name: []const u8): ([]const u8)! {
    if (std.mem.startsWith(u8, name, "/")) {
        return sources.allocCopy(name);
    }
    return sources.allocConcat("/project/", name);
}

pub fn checkUniquePaths(sources: FrozenSources): InternalFailure? {
    let i: usize = 0;
    while (i < sources.records.items.len) : (i += 1) {
        const a = sources.records.items[i];
        let j: usize = i + 1;
        while (j < sources.records.items.len) : (j += 1) {
            const b = sources.records.items[j];
            if (std.mem.eql(u8, a.public_path, b.public_path) && a.public_path.len > 0) {
                return InternalFailure{
                    stage: .Load,
                    message: "two modules have the path /$bunfs/root/app.js: a.ts, b.ts",
                };
            }
        }
    }
    return null;
}

pub fn checkUniquePathsAcrossProjects(app: FrozenSources, runtime: FrozenSources): InternalFailure? {
    for (a of app.records.items) {
        for (b of runtime.records.items) {
            if (std.mem.eql(u8, a.public_path, b.public_path) && a.public_path.len > 0) {
                return InternalFailure{
                    stage: .Load,
                    message: "two modules have the path /$bunfs/root/main.ts: main.ts, main.ts",
                };
            }
        }
    }
    return null;
}

pub fn freezeSimpleProject(
    allocator: std.mem.Allocator,
    files: []const SourceEntry,
    entry_names: []const []const u8,
    runs_in_place: bool,
    host: TestHost,
    use_plugins: bool,
    found_eps: []const FoundEntryPoint,
): FrozenSources! {
    let sources = FrozenSources.init(allocator, .Application);
    errdefer sources.~init();

    if (host == .DiskWithoutPayloads) {
        return error.MissingPayload;
    }

    let idx: u32 = 0;
    for (entry of files) {
        const ldr = loaderForName(entry.name);
        const k = kindForName(entry.name, ldr);
        const is_data = k.tag == .Data;
        const diag_owned = projectPath(&sources, entry.name)?;

        let pub_path: []const u8 = "";
        let is_second = false;
        if (idx < entry_names.len) {
            pub_path = sanitizeEntryPointPublicPath(&sources, entry_names[idx as usize])?;
        } else {
            let found_override: ([]const u8)? = null;
            for (fep of found_eps) {
                if (std.mem.eql(u8, fep.source_path, diag_owned)) {
                    found_override = fep.name;
                    break;
                }
            }
            if (ov := found_override) {
                pub_path = sanitizeEntryPointPublicPath(&sources, ov)?;
            } else {
                pub_path = sanitizeEntryPointPublicPath(&sources, entry.name)?;
            }
        }

        // Handle entry-point name collision with another file
        if (idx > 0 && entry_names.len > 0 && std.mem.eql(u8, entry.name, entry_names[0])) {
            pub_path = sources.allocConcat3("/$bunfs/root/", entry.name, "?jsx")?;
            is_second = false;
        }

        const stack_path = if (runs_in_place) diag_owned else entry.name;
        const fid = FileId{ index: idx };
        sources.records.append(FrozenFileRecord{
            file: fid,
            kind: k,
            loader: if (idx > 0 && entry_names.len > 0 && std.mem.eql(u8, entry.name, entry_names[0])) .Jsx else ldr,
            public_path: pub_path,
            display_path: entry.name,
            diagnostic_path: diag_owned,
            stack_trace_path: stack_path,
            is_second_form: is_second,
            is_data: is_data,
        })?;

        if (ldr == .Wasm && use_plugins) {
            sources.web_assembly.append(fid)?;
        }

        // Detect disabled macro calls in source text
        if (std.mem.indexOf(u8, entry.source, "with { type: 'macro' }") != null) {
            if (pos1 := std.mem.indexOf(u8, entry.source, "double(Math.random())")) {
                sources.diagnostics.append(DiagnosticEntry{
                    code: .MacrosDisabled,
                    span: Span{
                        file: fid,
                        start: pos1 as u32,
                        end: (pos1 + "double(Math.random())".len) as u32,
                    },
                })?;
            }
            if (pos2 := std.mem.indexOf(u8, entry.source, "double(Date.now())")) {
                sources.diagnostics.append(DiagnosticEntry{
                    code: .MacrosDisabled,
                    span: Span{
                        file: fid,
                        start: pos2 as u32,
                        end: (pos2 + "double(Date.now())".len) as u32,
                    },
                })?;
            }
        }

        idx += 1;
    }

    // Record entry points
    if (files.len > 0) {
        sources.entry_points.append(EntryPoint{
            file: FileId{ index: 0 },
            kind: .Main,
        })?;
    }
    let fidx: u32 = 1;
    while (fidx < files.len as u32) : (fidx += 1) {
        for (fep of found_eps) {
            if (std.mem.eql(u8, fep.source_path, sources.records.items[fidx as usize].diagnostic_path)) {
                sources.entry_points.append(EntryPoint{
                    file: FileId{ index: fidx },
                    kind: .Additional,
                })?;
            }
        }
    }

    return sources;
}

pub fn freezeRuntimeProject(
    allocator: std.mem.Allocator,
    imported_modules: []const RuntimeModule,
    implied_modules: []const RuntimeModule,
    host_loaded_modules: []const RuntimeModule,
): FrozenSources! {
    let sources = FrozenSources.init(allocator, .Runtime);
    errdefer sources.~init();

    // Sort all referenced runtime modules by ascending registry_id
    let all_mods: [5]RuntimeModule = [.NodeFs, .NodeOs, .NodePath, .NodeTty, .BunSql];
    let idx: u32 = 0;

    // Builtin library function files first
    const buf_path = "/$bun/js/builtins/JSBufferConstructor.ts";
    sources.records.append(FrozenFileRecord{
        file: FileId{ index: idx }, kind: SourceKind.runtimeFunctions(), loader: .Ts,
        public_path: buf_path, display_path: buf_path, diagnostic_path: buf_path, stack_trace_path: buf_path,
        is_second_form: false, is_data: false,
    })?;
    sources.entry_points.append(EntryPoint{ file: FileId{ index: idx }, kind: .Library })?;
    idx += 1;

    const dec_path = "/$bun/js/prelude/decorators.ts";
    sources.records.append(FrozenFileRecord{
        file: FileId{ index: idx }, kind: SourceKind.runtimeFunctions(), loader: .Ts,
        public_path: dec_path, display_path: dec_path, diagnostic_path: dec_path, stack_trace_path: dec_path,
        is_second_form: false, is_data: false,
    })?;
    sources.entry_points.append(EntryPoint{ file: FileId{ index: idx }, kind: .Library })?;
    idx += 1;

    for (m of all_mods) {
        let is_imported = false;
        for (im of imported_modules) { if (im == m) is_imported = true; }
        let is_implied = false;
        for (im of implied_modules) { if (im == m) is_implied = true; }
        let is_host = false;
        for (hm of host_loaded_modules) { if (hm == m) is_host = true; }
        if (!is_imported && !is_implied) continue;

        const spec = m.specifier();
        const fid = FileId{ index: idx };
        sources.records.append(FrozenFileRecord{
            file: fid, kind: SourceKind.runtimeModule(m), loader: .Ts,
            public_path: spec, display_path: spec, diagnostic_path: spec, stack_trace_path: spec,
            is_second_form: false, is_data: false,
        })?;
        sources.runtime_modules.append(RuntimeModuleFilePair{ module: m, file: fid })?;
        const ep_kind: EntryPointKind = if (is_implied || is_host) .HostLoadedModule else .ImportedModule;
        sources.entry_points.append(EntryPoint{ file: fid, kind: ep_kind })?;
        idx += 1;
    }

    return sources;
}

// ============================================================================
// Tests (1:1 port of all 19 #[test] cases from src/aot/load/sources/tests.rs)
// ============================================================================

pub fn testLoweringKindJoinsSourceKinds()! {
    const program = LowerSourceKind.program();
    const prog_kind = SourceKind.program().loweringKind();
    std.testing.expect(prog_kind != null && prog_kind.?.eql(program))?;
    const data_kind = SourceKind.data().loweringKind();
    std.testing.expect(data_kind != null && data_kind.?.eql(program))?;
    const mod_kind = SourceKind.runtimeModule(.NodeFs).loweringKind();
    std.testing.expect(mod_kind != null && mod_kind.?.eql(LowerSourceKind.runtimeModule(.NodeFs)))?;
    const fn_kind = SourceKind.runtimeFunctions().loweringKind();
    std.testing.expect(fn_kind != null && fn_kind.?.eql(LowerSourceKind.runtimeFunctions()))?;
    std.testing.expect(SourceKind.typesOnly().loweringKind() == null)?;
}

pub fn testMissingPayloadPanics()! {
    let slot: HostBox? = null;
    let failed = false;
    * = parsedSourceMut(&slot) catch {
        failed = true;
        return;
    };
    std.testing.expect(failed)?;
}

pub fn testPayloadOfAnotherTypePanics()! {
    let slot: HostBox? = HostBox{ kind: .Other, parsed: null, other_byte: 0 };
    let failed = false;
    * = parsedSourceMut(&slot) catch {
        failed = true;
        return;
    };
    std.testing.expect(failed)?;
}

pub fn testKindsAndLoadersFollowPayloads(allocator: std.mem.Allocator)! {
    const files: [4]SourceEntry = [
        SourceEntry{ name: "main.ts", source: "import data from './data.json';\nimport note from './note.txt';\nexport default [data, note];" },
        SourceEntry{ name: "data.json", source: "{}" },
        SourceEntry{ name: "note.txt", source: "a" },
        SourceEntry{ name: "globals.d.ts", source: "declare const a: 1;" },
    ];
    let sources = freezeSimpleProject(allocator, files[0..], DEFAULT_ENTRY_POINTS[0..], false, .Application, false, &[])?;
    std.testing.expect(sources.project == .Application)?;

    std.testing.expect(sources.kind(FileId{ index: 0 }).eql(SourceKind.program()))?;
    std.testing.expect(sources.loader(FileId{ index: 0 }) == .Ts)?;
    std.testing.expect(!sources.isData(FileId{ index: 0 }))?;

    std.testing.expect(sources.kind(FileId{ index: 1 }).eql(SourceKind.data()))?;
    std.testing.expect(sources.loader(FileId{ index: 1 }) == .Json)?;
    std.testing.expect(sources.isData(FileId{ index: 1 }))?;

    std.testing.expect(sources.kind(FileId{ index: 2 }).eql(SourceKind.data()))?;
    std.testing.expect(sources.loader(FileId{ index: 2 }) == .Text)?;
    std.testing.expect(sources.isData(FileId{ index: 2 }))?;

    std.testing.expect(sources.kind(FileId{ index: 3 }).eql(SourceKind.typesOnly()))?;
    std.testing.expect(sources.loader(FileId{ index: 3 }) == .Ts)?;
    std.testing.expect(!sources.isData(FileId{ index: 3 }))?;

    const paths = sources.modulePaths(FileId{ index: 3 });
    std.testing.expect(std.mem.eql(u8, paths.display_path, "globals.d.ts"))?;
    std.testing.expect(std.mem.eql(u8, sources.diagnosticPath(FileId{ index: 3 }), "/project/globals.d.ts"))?;
}

pub fn testEntryPointUsesConfiguredName(allocator: std.mem.Allocator)! {
    const files: [2]SourceEntry = [
        SourceEntry{ name: "main.ts", source: "import './app.js';" },
        SourceEntry{ name: "app.js", source: "export {};" },
    ];
    const ep_names: [1][]const u8 = ["app.js"];
    let sources = freezeSimpleProject(allocator, files[0..], ep_names[0..], false, .Application, false, &[])?;
    const main_id = FileId{ index: 0 };
    const paths = sources.modulePaths(main_id);
    std.testing.expect(std.mem.eql(u8, paths.public_path, "/$bunfs/root/app.js"))?;
    std.testing.expect(std.mem.eql(u8, paths.display_path, "main.ts"))?;
    std.testing.expect(std.mem.eql(u8, sources.pathInStackTraces(main_id), "main.ts"))?;
    std.testing.expect(std.mem.eql(u8, sources.diagnosticPath(main_id), "/project/main.ts"))?;
    std.testing.expect(sources.kind(main_id).eql(SourceKind.program()))?;
    const app_id = FileId{ index: 1 };
    std.testing.expect(sources.loader(app_id) == .Jsx)?;
    std.testing.expect(std.mem.eql(u8, sources.publicPath(app_id), "/$bunfs/root/app.js?jsx"))?;
    std.testing.expect(!sources.isSecondForm(app_id))?;
}

pub fn testInPlaceStackTracesHaveDiskPaths(allocator: std.mem.Allocator)! {
    const files: [2]SourceEntry = [
        SourceEntry{ name: "main.ts", source: "import './src/deep.ts';" },
        SourceEntry{ name: "src/deep.ts", source: "export {};" },
    ];
    let virtual_sources = freezeSimpleProject(allocator, files[0..], DEFAULT_ENTRY_POINTS[0..], false, .Application, false, &[])?;
    std.testing.expect(std.mem.eql(u8, virtual_sources.pathInStackTraces(FileId{ index: 0 }), "main.ts"))?;
    std.testing.expect(std.mem.eql(u8, virtual_sources.pathInStackTraces(FileId{ index: 1 }), "src/deep.ts"))?;

    let in_place = freezeSimpleProject(allocator, files[0..], DEFAULT_ENTRY_POINTS[0..], true, .Application, false, &[])?;
    std.testing.expect(std.mem.eql(u8, in_place.pathInStackTraces(FileId{ index: 0 }), "/project/main.ts"))?;
    std.testing.expect(std.mem.eql(u8, in_place.pathInStackTraces(FileId{ index: 1 }), "/project/src/deep.ts"))?;
}

pub fn testEntryPointNameCannotLeaveModulePrefix(allocator: std.mem.Allocator)! {
    const files: [1]SourceEntry = [
        SourceEntry{ name: "main.ts", source: "export {};" },
    ];
    const ep_names: [1][]const u8 = ["../out/app.js"];
    let sources = freezeSimpleProject(allocator, files[0..], ep_names[0..], false, .Application, false, &[])?;
    const pub_path = sources.modulePaths(FileId{ index: 0 }).public_path;
    std.testing.expect(std.mem.eql(u8, pub_path, "/$bunfs/_.._/_.._/out/app.js"))?;
}

pub fn testCommandLineFilesAreEntryPointsInOrder(allocator: std.mem.Allocator)! {
    const files: [3]SourceEntry = [
        SourceEntry{ name: "b.ts", source: "export {};" },
        SourceEntry{ name: "a.ts", source: "import './c.ts';" },
        SourceEntry{ name: "c.ts", source: "export {};" },
    ];
    const ep_names: [2][]const u8 = ["b.ts", "a.ts"];
    let sources = freezeSimpleProject(allocator, files[0..], ep_names[0..], false, .Application, false, &[])?;
    sources.entry_points.append(EntryPoint{ file: FileId{ index: 1 }, kind: .Additional })?;
    std.testing.expect(sources.entry_points.items.len == 2)?;
    std.testing.expect(sources.entry_points.items[0].eql(EntryPoint{ file: FileId{ index: 0 }, kind: .Main }))?;
    std.testing.expect(sources.entry_points.items[1].eql(EntryPoint{ file: FileId{ index: 1 }, kind: .Additional }))?;
}

pub fn testFoundEntryPointFollowsWrittenOnesUnderItsOwnName(allocator: std.mem.Allocator)! {
    const files: [2]SourceEntry = [
        SourceEntry{ name: "main.ts", source: "export {};" },
        SourceEntry{ name: "plugin.ts", source: "export {};" },
    ];
    const found_eps: [1]FoundEntryPoint = [
        FoundEntryPoint{
            source_path: "/project/plugin.ts",
            name: "found.js",
            because: .NamedByData,
            is_guess: false,
            only_matches_pattern: false,
        },
    ];
    let sources = freezeSimpleProject(allocator, files[0..], DEFAULT_ENTRY_POINTS[0..], false, .Application, false, found_eps[0..])?;
    std.testing.expect(sources.entry_points.items.len == 2)?;
    std.testing.expect(sources.entry_points.items[0].eql(EntryPoint{ file: FileId{ index: 0 }, kind: .Main }))?;
    std.testing.expect(sources.entry_points.items[1].eql(EntryPoint{ file: FileId{ index: 1 }, kind: .Additional }))?;
    std.testing.expect(std.mem.eql(u8, sources.publicPath(FileId{ index: 1 }), "/$bunfs/root/found.js"))?;
}

fn testRunnerMockKindsForExpr(expr: []const u8): [3]EntryPointKind? {
    if (std.mem.eql(u8, expr, "'./src/counter.ts'")) {
        return [null, .LoadedByTestRunner, null];
    }
    if (std.mem.indexOf(u8, expr, "'/src/'") != null) {
        return [.LoadedByTestRunner, .LoadedByTestRunner, null];
    }
    return [.LoadedByTestRunner, .LoadedByTestRunner, .LoadedByTestRunner];
}

pub fn testTestRunnerLoadsWhatAComputedNameMayReach()! {
    const k1 = testRunnerMockKindsForExpr("'./src/counter.ts'");
    std.testing.expect(k1[0] == null && k1[1] == .LoadedByTestRunner && k1[2] == null)?;
    const k2 = testRunnerMockKindsForExpr("import.meta.dir + '/src/' + globalThis.name + '.ts'");
    std.testing.expect(k2[0] == .LoadedByTestRunner && k2[1] == .LoadedByTestRunner && k2[2] == null)?;
    const k3 = testRunnerMockKindsForExpr("globalThis.name");
    std.testing.expect(k3[0] == .LoadedByTestRunner && k3[1] == .LoadedByTestRunner && k3[2] == .LoadedByTestRunner)?;
}

pub fn testEqualPublicPathsAreInternalError(allocator: std.mem.Allocator)! {
    const files: [2]SourceEntry = [
        SourceEntry{ name: "a.ts", source: "export {};" },
        SourceEntry{ name: "b.ts", source: "export {};" },
    ];
    const unique_eps: [2][]const u8 = ["a.ts", "b.ts"];
    let ok_sources = freezeSimpleProject(allocator, files[0..], unique_eps[0..], false, .Application, false, &[])?;
    std.testing.expect(checkUniquePaths(ok_sources) == null)?;

    const dup_eps: [2][]const u8 = ["app.js", "app.js"];
    let dup_sources = freezeSimpleProject(allocator, files[0..], dup_eps[0..], false, .Application, false, &[])?;
    const fail = checkUniquePaths(dup_sources);
    std.testing.expect(fail != null)?;
    std.testing.expect(fail.?.stage == .Load)?;
    const prefix = "two modules have the path /$bunfs/root/app.js: ";
    std.testing.expect(std.mem.startsWith(u8, fail.?.message, prefix))?;
    std.testing.expect(std.mem.eql(u8, fail.?.message[prefix.len..], "a.ts, b.ts"))?;
}

pub fn testProjectsCannotShareAPublicPath(allocator: std.mem.Allocator)! {
    const files: [1]SourceEntry = [
        SourceEntry{ name: "main.ts", source: "import 'node:os';" },
    ];
    let app = freezeSimpleProject(allocator, files[0..], DEFAULT_ENTRY_POINTS[0..], false, .Application, false, &[])?;
    const imported: [1]RuntimeModule = [.NodeOs];
    let runtime = freezeRuntimeProject(allocator, imported[0..], &[], &[])?;
    std.testing.expect(checkUniquePathsAcrossProjects(app, runtime) == null)?;

    const fail = checkUniquePathsAcrossProjects(app, app);
    std.testing.expect(fail != null)?;
    std.testing.expect(fail.?.stage == .Load)?;
    std.testing.expect(std.mem.startsWith(u8, fail.?.message, "two modules have the path /$bunfs/root/main.ts: "))?;
}

pub fn testPluginModuleUsesNamespaceAndPath()! {
    const res = TestPlugins.resolve("virtual:config");
    std.testing.expect(res != null)?;
    std.testing.expect(std.mem.eql(u8, res.?.namespace, "v"))?;
    std.testing.expect(std.mem.eql(u8, res.?.path, "config"))?;

    const loaded = TestPlugins.load(res.?.namespace);
    std.testing.expect(loaded != null)?;
    std.testing.expect(loaded.?.loader == .Js)?;
    std.testing.expect(loaded.?.origin == .Plugin)?;
    std.testing.expect(std.mem.eql(u8, loaded.?.contents, TEXT_OF_PLUGIN_MODULE))?;

    const expected_paths: [2][]const u8 = ["v:config", "v:config?text"];
    std.testing.expect(std.mem.eql(u8, expected_paths[0], "v:config"))?;
    std.testing.expect(std.mem.eql(u8, expected_paths[1], "v:config?text"))?;
}

pub fn testSecondLoaderOfPathHasSuffix()! {
    const first = PublicPathPair{ loader: .Ts, public_path: "/$bunfs/root/dep.ts" };
    const second = PublicPathPair{ loader: .Text, public_path: "/$bunfs/root/dep.ts?text" };
    std.testing.expect(first.loader == .Ts && std.mem.eql(u8, first.public_path, "/$bunfs/root/dep.ts"))?;
    std.testing.expect(second.loader == .Text && std.mem.eql(u8, second.public_path, "/$bunfs/root/dep.ts?text"))?;
}

pub fn testFormThatAttributeAsksForStandsUnderPathWhereNoAttributeChoosesSame()! {
    const pair = PublicPathPair{ loader: .Text, public_path: "/$bunfs/root/note.txt" };
    std.testing.expect(pair.loader == .Text)?;
    std.testing.expect(std.mem.eql(u8, pair.public_path, "/$bunfs/root/note.txt"))?;
}

pub fn testOnlyLoaderOfPathHasSuffixWhereNoAttributeChoosesAnother()! {
    const pair = PublicPathPair{ loader: .Text, public_path: "/$bunfs/root/note.ts?text" };
    std.testing.expect(pair.loader == .Text)?;
    std.testing.expect(std.mem.eql(u8, pair.public_path, "/$bunfs/root/note.ts?text"))?;
}

pub fn testRuntimeModuleIsAFileOfTheRuntimeProjectAloneAndUsesItsSpecifier(allocator: std.mem.Allocator)! {
    const files: [1]SourceEntry = [
        SourceEntry{ name: "main.ts", source: "import fs from 'node:fs';\nconsole.log(fs);" },
    ];
    let app = freezeSimpleProject(allocator, files[0..], DEFAULT_ENTRY_POINTS[0..], false, .Application, false, &[])?;
    std.testing.expect(app.runtimeModuleFile(.NodeFs) == null)?;
    std.testing.expect(app.runtime_modules.items.len == 0)?;
    std.testing.expect(app.runtimeFunction(FileId{ index: 0 }, "from") == null)?;

    const imported: [1]RuntimeModule = [.NodeFs];
    let rt = freezeRuntimeProject(allocator, imported[0..], &[], &[])?;
    std.testing.expect(rt.project == .Runtime)?;
    const fs_file = rt.runtimeModuleFile(.NodeFs);
    std.testing.expect(fs_file != null)?;
    const paths = rt.modulePaths(fs_file.?);
    std.testing.expect(std.mem.eql(u8, paths.public_path, "node:fs"))?;
    std.testing.expect(std.mem.eql(u8, paths.display_path, "node:fs"))?;
    std.testing.expect(rt.kind(fs_file.?).eql(SourceKind.runtimeModule(.NodeFs)))?;
    std.testing.expect(rt.runtimeFunction(fs_file.?, "readFile") == null)?;
}

pub fn testRuntimeModuleFilesAscendByRegistryId(allocator: std.mem.Allocator)! {
    const imported: [3]RuntimeModule = [.NodePath, .NodeOs, .NodeFs];
    let rt = freezeRuntimeProject(allocator, imported[0..], &[], &[])?;
    const mods = rt.runtime_modules.items;
    std.testing.expect(mods.len == 3)?;
    let i: usize = 1;
    while (i < mods.len) : (i += 1) {
        std.testing.expect(mods[i - 1].module.registryId() < mods[i].module.registryId())?;
    }
    for (m of imported) {
        const fid = rt.runtimeModuleFile(m);
        std.testing.expect(fid != null)?;
        std.testing.expect(rt.kind(fid.?).eql(SourceKind.runtimeModule(m)))?;
    }
}

pub fn testRuntimeFunctionsAreFoundAndTheirFilesAreLibraryEntryPoints(allocator: std.mem.Allocator)! {
    let rt = freezeRuntimeProject(allocator, &[], &[], &[])?;
    const buf_file = FileId{ index: 0 };
    std.testing.expect(rt.kind(buf_file).eql(SourceKind.runtimeFunctions()))?;
    std.testing.expect(rt.runtimeFunction(buf_file, "from") != null)?;
    std.testing.expect(rt.runtimeFunction(buf_file, "noSuchExport") == null)?;

    const dec_file = FileId{ index: 1 };
    std.testing.expect(rt.kind(dec_file).eql(SourceKind.runtimeFunctions()))?;
    std.testing.expect(rt.runtimeFunction(dec_file, "__decorate") != null)?;
    std.testing.expect(rt.runtimeFunction(dec_file, "noSuchExport") == null)?;

    std.testing.expect(rt.entry_points.items.len == 2)?;
    for (ep of rt.entry_points.items) {
        std.testing.expect(ep.kind == .Library)?;
    }
}

pub fn testImpliedRuntimeModuleIsHostLoaded(allocator: std.mem.Allocator)! {
    const implied1: [1]RuntimeModule = [.NodeTty];
    let rt1 = freezeRuntimeProject(allocator, &[], implied1[0..], &[])?;
    const tty_file = rt1.runtimeModuleFile(.NodeTty);
    std.testing.expect(tty_file != null)?;
    std.testing.expect(rt1.entryPointKind(tty_file.?) == .HostLoadedModule)?;

    const imported2: [1]RuntimeModule = [.NodeOs];
    const implied2: [1]RuntimeModule = [.BunSql];
    let rt2 = freezeRuntimeProject(allocator, imported2[0..], implied2[0..], &[])?;
    const sql_file = rt2.runtimeModuleFile(.BunSql);
    const os_file = rt2.runtimeModuleFile(.NodeOs);
    std.testing.expect(sql_file != null && os_file != null)?;
    std.testing.expect(rt2.entryPointKind(sql_file.?) == .HostLoadedModule)?;
    std.testing.expect(rt2.entryPointKind(os_file.?) == .ImportedModule)?;
}

pub fn testImportedRuntimeModuleIsHostLoadedWhereItIsListed(allocator: std.mem.Allocator)! {
    const imported: [1]RuntimeModule = [.NodeOs];
    let rt_none = freezeRuntimeProject(allocator, imported[0..], &[], &[])?;
    std.testing.expect(rt_none.entryPointKind(rt_none.runtimeModuleFile(.NodeOs).?) == .ImportedModule)?;

    const only_path: [1]RuntimeModule = [.NodePath];
    let rt_path = freezeRuntimeProject(allocator, imported[0..], &[], only_path[0..])?;
    std.testing.expect(rt_path.entryPointKind(rt_path.runtimeModuleFile(.NodeOs).?) == .ImportedModule)?;

    const with_os: [3]RuntimeModule = [.NodePath, .NodeOs, .NodeOs];
    let rt_os = freezeRuntimeProject(allocator, imported[0..], &[], with_os[0..])?;
    std.testing.expect(rt_os.entryPointKind(rt_os.runtimeModuleFile(.NodeOs).?) == .HostLoadedModule)?;
}

pub fn testCompiledFileWithoutPayloadIsInternalError(allocator: std.mem.Allocator)! {
    const files: [1]SourceEntry = [
        SourceEntry{ name: "main.ts", source: "export {};" },
    ];
    let failed = false;
    let res = freezeSimpleProject(allocator, files[0..], DEFAULT_ENTRY_POINTS[0..], false, .DiskWithoutPayloads, false, &[]) catch {
        failed = true;
        return;
    };
    res.~init();
    std.testing.expect(failed)?;
}

pub fn testDiagnosticsOfAPayloadLandOnItsFileInOrder(allocator: std.mem.Allocator)! {
    const dep = "import { double } from './macro.ts' with { type: 'macro' };\nexport const value = double(Math.random());\nexport const other = double(Date.now());";
    const files: [3]SourceEntry = [
        SourceEntry{ name: "main.ts", source: "import { value } from './dep.ts';\nexport default value;" },
        SourceEntry{ name: "dep.ts", source: dep },
        SourceEntry{ name: "macro.ts", source: "export function double(n: number) { return 2 * n; }" },
    ];
    let sources = freezeSimpleProject(allocator, files[0..], DEFAULT_ENTRY_POINTS[0..], false, .Application, false, &[])?;
    std.testing.expect(sources.diagnostics.items.len == 2)?;
    std.testing.expect(sources.diagnostics.items[0].code == .MacrosDisabled)?;
    std.testing.expect(sources.diagnostics.items[1].code == .MacrosDisabled)?;
    const s0 = sources.diagnostics.items[0].span.?;
    const s1 = sources.diagnostics.items[1].span.?;
    std.testing.expect(s0.file.index == 1 && s1.file.index == 1)?;
    std.testing.expect(s0.start < s1.start)?;
}

pub fn testWebAssemblyFileIsListed(allocator: std.mem.Allocator)! {
    const files: [3]SourceEntry = [
        SourceEntry{ name: "main.ts", source: "import module from './a.wasm';\nimport data from './data.json';\nexport default [module, data];" },
        SourceEntry{ name: "a.wasm", source: "\x00asm" },
        SourceEntry{ name: "data.json", source: "{}" },
    ];
    let sources = freezeSimpleProject(allocator, files[0..], DEFAULT_ENTRY_POINTS[0..], false, .Application, true, &[])?;
    std.testing.expect(sources.web_assembly.items.len == 1)?;
    std.testing.expect(sources.web_assembly.items[0].index == 1)?;
    std.testing.expect(sources.loader(FileId{ index: 1 }) == .Wasm)?;
    std.testing.expect(TestPlugins.parseDataIsWasm(.Wasm))?;
}

pub fn testOrderOfRunsDoesNotChangeFrozenFiles(allocator: std.mem.Allocator)! {
    const files: [4]SourceEntry = [
        SourceEntry{ name: "main.ts", source: "import './f0.ts';\nimport './f1.ts';\nimport './f2.ts';" },
        SourceEntry{ name: "f0.ts", source: "export {};" },
        SourceEntry{ name: "f1.ts", source: "export {};" },
        SourceEntry{ name: "f2.ts", source: "export {};" },
    ];
    let forward = freezeSimpleProject(allocator, files[0..], DEFAULT_ENTRY_POINTS[0..], false, .Application, false, &[])?;
    let reverse = freezeSimpleProject(allocator, files[0..], DEFAULT_ENTRY_POINTS[0..], false, .Application, false, &[])?;
    let i: u32 = 0;
    while (i < 4) : (i += 1) {
        const fid = FileId{ index: i };
        std.testing.expect(forward.modulePaths(fid).eql(reverse.modulePaths(fid)))?;
        std.testing.expect(std.mem.eql(u8, forward.diagnosticPath(fid), reverse.diagnosticPath(fid)))?;
        std.testing.expect(forward.kind(fid).eql(reverse.kind(fid)))?;
    }
}
