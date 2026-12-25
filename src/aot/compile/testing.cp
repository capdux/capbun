// Source: bun-v1.5.0 src/aot/compile/testing.rs | Eco: decouple

pub const PROJECT_DIRECTORY: []const u8 = "/project";
pub const CONFIGURATION_FILE: []const u8 = "tsconfig.json";
pub const VIRTUAL_ROOT: []const u8 = "/$bunfs/root/";
pub const TYPED_PACKAGE_JSON: []const u8 = "{\"name\":\"p\",\"version\":\"1.0.0\",\"type\":\"module\",\"exports\":{\"aot\":\"./x.aot.ts\",\"default\":\"./x.js\"}}";

pub const ProjectId = enum(u8) {
    application = 0,
    runtime = 1,
};

pub const Stage = enum(u8) {
    load = 0,
    bind_modules = 1,
    check_and_lower = 2,
    link = 3,

    fn label(): []const u8 {
        return switch (_) {
            .load => "load",
            .bind_modules => "bind_modules",
            .check_and_lower => "check_and_lower",
            .link => "link",
        };
    }
};

pub const ReactCompilerMode = enum(u8) {
    disabled = 0,
    enabled = 1,
};

pub const JsxRuntime = enum(u8) {
    classic = 0,
    automatic = 1,
};

pub struct JsxSettings {
    runtime: JsxRuntime = .automatic,
    is_development: bool = false,
    factory: []const u8 = "React.createElement",
    fragment: []const u8 = "React.Fragment",
    import_source: []const u8 = "react",
}

pub struct TranspileSettings {
    jsx: JsxSettings = JsxSettings{},
    experimental_decorators: bool = false,
    emits_decorator_metadata: bool = false,
    use_define_for_class_fields: bool? = null,
    bun_run_assigns_class_fields: bool = false,

    static fn defaults(): TranspileSettings {
        return TranspileSettings{};
    }
}

pub struct AotOptions {
    thread_count: u32? = 1,
    entry_points_run_again: bool = false,
    admits_inspector: bool = false,
}

pub struct LimitValues {
    max_functions: usize = 65536,
    max_modules: usize = 4096,

    static fn forHost(): LimitValues {
        return LimitValues{};
    }
}

pub struct LoweringOptions {
    keep_library_code: bool = false,
    emit_debug_names: bool = false,
}

pub struct TestRunOptions {
    has_globals_of_vitest: bool = false,
    entry_point_imports_vitest: bool = false,
}

pub struct FileEntry {
    name: []const u8,
    text: []const u8,
}

pub struct OwnedPath {
    bytes: std.array_list.Managed(u8),

    static fn init(allocator: std.mem.Allocator, text: []const u8): OwnedPath! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(text)?;
        return OwnedPath{ bytes: buf };
    }

    ~init() {
        _.bytes.deinit();
    }

    fn slice(): []const u8 {
        return _.bytes.items;
    }
}

pub struct InMemoryFile {
    path: OwnedPath,
    content: OwnedPath,

    ~init() {
        _.path.~init();
        _.content.~init();
    }
}

pub struct LogNote {
    text: []const u8,
}

pub struct LogLocation {
    file: []const u8,
    line: u32,
    column: u32,
}

pub struct LogMessage {
    location: LogLocation? = null,
    text: []const u8,
    notes: []const LogNote = EMPTY_NOTES[0..0],
}

const EMPTY_NOTES: [0]LogNote = undefined;

pub struct BuildLog {
    messages: std.array_list.Managed(LogMessage),

    static fn init(allocator: std.mem.Allocator): BuildLog {
        return BuildLog{ messages: std.array_list.Managed(LogMessage).init(allocator) };
    }

    ~init() {
        _.messages.deinit();
    }

    fn push(*_, msg: LogMessage)! {
        _.messages.append(msg)?;
    }

    fn hasErrors(): bool {
        return _.messages.items.len > 0;
    }
}

pub struct BuildFailure {
    stage: Stage,
}

pub struct PathOptions {
    module_prefix: []const u8 = VIRTUAL_ROOT,
    root_directory: []const u8 = PROJECT_DIRECTORY,
    entry_point_names: std.array_list.Managed(OwnedPath),

    static fn init(allocator: std.mem.Allocator, root_dir: []const u8): PathOptions {
        return PathOptions{
            module_prefix: VIRTUAL_ROOT,
            root_directory: root_dir,
            entry_point_names: std.array_list.Managed(OwnedPath).init(allocator),
        };
    }

    ~init() {
        for (*item of _.entry_point_names.items) {
            item.~init();
        }
        _.entry_point_names.deinit();
    }
}

pub struct RunnerPaths {
    test_files: std.array_list.Managed(OwnedPath),
    preloads: std.array_list.Managed(OwnedPath),

    static fn init(allocator: std.mem.Allocator): RunnerPaths {
        return RunnerPaths{
            test_files: std.array_list.Managed(OwnedPath).init(allocator),
            preloads: std.array_list.Managed(OwnedPath).init(allocator),
        };
    }

    ~init() {
        for (*item of _.test_files.items) {
            item.~init();
        }
        _.test_files.deinit();
        for (*item of _.preloads.items) {
            item.~init();
        }
        _.preloads.deinit();
    }
}

pub struct BindInputSummary {
    project: ProjectId,
    runs_tests: bool,
    runner_starts_entry_points: bool,
    written_entry_point_count: usize,
    entry_points_run_again: bool,
    mocks_any_module: bool,
    hands_on_any_module: bool,
    any_module_loads_again: bool,
    admits_inspector: bool,
}

pub struct LoweredFileSummary {
    file_id: u32,
    path: []const u8,
    replaced_builtins_count: usize,
    added_names_count: usize,
    has_early_error: bool,
}

pub struct TemporaryDirectory {
    path_buf: OwnedPath,
    created: bool,

    static fn init(allocator: std.mem.Allocator, name: []const u8): TemporaryDirectory! {
        let full = std.array_list.Managed(u8).init(allocator);
        errdefer full.deinit();
        full.appendSlice("/tmp/bun_aot_")?;
        full.appendSlice(name)?;
        std.fs.cwd().deleteTree(full.items) catch {};
        std.fs.cwd().makePath(full.items)?;
        return TemporaryDirectory{
            path_buf: OwnedPath{ bytes: full },
            created: true,
        };
    }

    ~init() {
        if (_.created) {
            std.fs.cwd().deleteTree(_.path_buf.slice()) catch {};
            _.created = false;
        }
        _.path_buf.~init();
    }

    fn path(): []const u8 {
        return _.path_buf.slice();
    }

    fn writeFile(allocator: std.mem.Allocator, rel_path: []const u8, text: []const u8)! {
        let full = std.array_list.Managed(u8).init(allocator);
        defer full.deinit();
        full.appendSlice(_.path_buf.slice())?;
        full.append('/')?;
        full.appendSlice(rel_path)?;
        if (dir_name := std.fs.path.dirname(full.items)) {
            std.fs.cwd().makePath(dir_name)?;
        }
        let f = std.fs.cwd().createFile(full.items, .{})?;
        defer f.close();
        f.writeAll(text)?;
    }
}

pub struct TestProject {
    allocator: std.mem.Allocator,
    aot: AotOptions = AotOptions{},
    directory: []const u8 = PROJECT_DIRECTORY,
    entry_points: std.array_list.Managed(OwnedPath),
    in_memory_files: std.array_list.Managed(InMemoryFile),
    limits: LimitValues = LimitValues.forHost(),
    root_directory: ([]const u8)? = null,
    react_compiler: ReactCompilerMode = .disabled,
    runs_tests: bool = false,
    entry_point_imports_vitest: bool = false,
    preload_count: usize = 0,
    keeps_library_code_without_names: bool = false,
    builds_executable: bool = false,

    static fn onDisk(allocator: std.mem.Allocator, directory: []const u8, entries: []const []const u8): TestProject! {
        let proj = TestProject{
            allocator: allocator,
            directory: directory,
            entry_points: std.array_list.Managed(OwnedPath).init(allocator),
            in_memory_files: std.array_list.Managed(InMemoryFile).init(allocator),
        };
        errdefer proj.~init();
        for (ep of entries) {
            proj.entry_points.append(OwnedPath.init(allocator, ep)?)?;
        }
        return proj;
    }

    static fn withEntryPoints(
        allocator: std.mem.Allocator,
        files: []const FileEntry,
        entry_point_count: usize,
        settings: TranspileSettings,
    ): TestProject! {
        if (entry_point_count == 0 || entry_point_count > files.len) {
            return error.InvalidEntryPointCount;
        }
        let proj = TestProject{
            allocator: allocator,
            directory: PROJECT_DIRECTORY,
            entry_points: std.array_list.Managed(OwnedPath).init(allocator),
            in_memory_files: std.array_list.Managed(InMemoryFile).init(allocator),
        };
        errdefer proj.~init();

        let idx: usize = 0;
        while (idx < entry_point_count) : (idx += 1) {
            proj.entry_points.append(OwnedPath.init(allocator, files[idx].name)?)?;
        }

        let has_config = false;
        for (f of files) {
            if (std.mem.eql(u8, f.name, CONFIGURATION_FILE)) {
                has_config = true;
            }
            let mem_path = inMemoryPath(allocator, f.name)?;
            errdefer mem_path.~init();
            let content = OwnedPath.init(allocator, f.text)?;
            errdefer content.~init();
            proj.in_memory_files.append(InMemoryFile{ path: move mem_path, content: move content })?;
        }
        if (!has_config) {
            let cfg_path = inMemoryPath(allocator, CONFIGURATION_FILE)?;
            errdefer cfg_path.~init();
            let cfg_text = writeConfiguration(allocator, settings)?;
            errdefer cfg_text.~init();
            proj.in_memory_files.append(InMemoryFile{ path: move cfg_path, content: move cfg_text })?;
        }
        return proj;
    }

    static fn init(allocator: std.mem.Allocator, files: []const FileEntry, settings: TranspileSettings): TestProject! {
        return TestProject.withEntryPoints(allocator, files, 1, settings);
    }

    ~init() {
        for (*ep of _.entry_points.items) {
            ep.~init();
        }
        _.entry_points.deinit();
        for (*im of _.in_memory_files.items) {
            im.~init();
        }
        _.in_memory_files.deinit();
    }

    fn withAotOptions(*_, aot: AotOptions) {
        const merged_threads = aot.thread_count ?? _.aot.thread_count;
        _.aot = aot;
        _.aot.thread_count = merged_threads;
    }

    fn withReactCompiler(*_, mode: ReactCompilerMode) {
        _.react_compiler = mode;
    }

    fn computePathOptions(allocator: std.mem.Allocator): PathOptions! {
        const root = _.root_directory ?? _.directory;
        let opts = PathOptions.init(allocator, root);
        errdefer opts.~init();
        for (ep of _.entry_points.items) {
            if (root_dir := _.root_directory) {
                let joined = std.array_list.Managed(u8).init(allocator);
                defer joined.deinit();
                joined.appendSlice(_.directory)?;
                joined.append('/')?;
                joined.appendSlice(ep.slice())?;
                if (!std.mem.startsWith(u8, joined.items, root_dir)) {
                    return error.EntryPointOutsideRoot;
                }
                let rest = joined.items[root_dir.len..];
                if (rest.len > 0 && rest[0] == '/') {
                    rest = rest[1..];
                }
                opts.entry_point_names.append(OwnedPath.init(allocator, rest)?)?;
            } else {
                opts.entry_point_names.append(OwnedPath.init(allocator, ep.slice())?)?;
            }
        }
        return opts;
    }

    fn pathsListedByRunner(allocator: std.mem.Allocator): RunnerPaths! {
        let out = RunnerPaths.init(allocator);
        errdefer out.~init();
        if (!_.runs_tests) return out;
        const total = _.entry_points.items.len;
        const split_at = if (_.preload_count <= total) total - _.preload_count else 0;
        let idx: usize = 0;
        while (idx < total) : (idx += 1) {
            let full = std.array_list.Managed(u8).init(allocator);
            errdefer full.deinit();
            full.appendSlice(_.directory)?;
            full.append('/')?;
            full.appendSlice(_.entry_points.items[idx].slice())?;
            if (idx < split_at) {
                out.test_files.append(OwnedPath{ bytes: full })?;
            } else {
                out.preloads.append(OwnedPath{ bytes: full })?;
            }
        }
        return out;
    }

    fn bindInputSummary(project: ProjectId): BindInputSummary {
        return BindInputSummary{
            project: project,
            runs_tests: _.runs_tests,
            runner_starts_entry_points: if (project == .application) _.runs_tests else false,
            written_entry_point_count: _.entry_points.items.len,
            entry_points_run_again: _.aot.entry_points_run_again,
            mocks_any_module: false,
            hands_on_any_module: _.aot.admits_inspector,
            any_module_loads_again: _.runs_tests,
            admits_inspector: _.aot.admits_inspector,
        };
    }
}

pub fn inMemoryPath(allocator: std.mem.Allocator, name: []const u8): OwnedPath! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    if (std.mem.startsWith(u8, name, VIRTUAL_ROOT)) {
        out.appendSlice(name)?;
    } else {
        out.appendSlice(PROJECT_DIRECTORY)?;
        out.append('/')?;
        out.appendSlice(name)?;
    }
    return OwnedPath{ bytes: out };
}

pub fn writeConfiguration(allocator: std.mem.Allocator, settings: TranspileSettings): OwnedPath! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    const jsx_emit: []const u8 = switch (settings.jsx.runtime) {
        .classic => "react",
        .automatic => if (settings.jsx.is_development) "react-jsxdev" else "react-jsx",
    };
    out.appendSlice("{\"compilerOptions\":{\"lib\":[\"ESNext\"],\"target\":\"ESNext\",\"module\":\"Preserve\",\"moduleDetection\":\"force\",\"jsx\":\"")?;
    out.appendSlice(jsx_emit)?;
    out.appendSlice("\",\"allowJs\":true,\"moduleResolution\":\"bundler\",\"allowImportingTsExtensions\":true,\"noEmit\":true,\"strict\":true,\"skipLibCheck\":true")?;
    switch (settings.jsx.runtime) {
        .classic => {
            out.appendSlice(",\"jsxFactory\":\"")?;
            out.appendSlice(settings.jsx.factory)?;
            out.appendSlice("\",\"jsxFragmentFactory\":\"")?;
            out.appendSlice(settings.jsx.fragment)?;
            out.append('"')?;
        },
        .automatic => {
            out.appendSlice(",\"jsxImportSource\":\"")?;
            out.appendSlice(settings.jsx.import_source)?;
            out.append('"')?;
        },
    }
    out.appendSlice(",\"experimentalDecorators\":")?;
    out.appendSlice(if (settings.experimental_decorators) "true" else "false")?;
    out.appendSlice(",\"emitDecoratorMetadata\":")?;
    out.appendSlice(if (settings.emits_decorator_metadata) "true" else "false")?;
    if (uses_define := settings.use_define_for_class_fields) {
        out.appendSlice(",\"useDefineForClassFields\":")?;
        out.appendSlice(if (uses_define) "true" else "false")?;
    }
    out.appendSlice("}}")?;
    return OwnedPath{ bytes: out };
}

pub fn describeMessages(allocator: std.mem.Allocator, log: BuildLog): OwnedPath! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let writer = out.writer();
    for (msg of log.messages.items) {
        if (loc := msg.location) {
            writer.print("{s}:{d}:{d}: ", .{ loc.file, loc.line, loc.column })?;
        }
        writer.print("{s}\n", .{ msg.text })?;
        for (note of msg.notes) {
            writer.print("  {s}\n", .{ note.text })?;
        }
    }
    return OwnedPath{ bytes: out };
}

pub fn findReplacedRuntimeSources(
    allocator: std.mem.Allocator,
    files: []const FileEntry,
): std.array_list.Managed(u32)! {
    let out = std.array_list.Managed(u32).init(allocator);
    errdefer out.deinit();
    let idx: u32 = 0;
    while (idx < files.len) : (idx += 1) {
        if (std.mem.startsWith(u8, files[idx].name, VIRTUAL_ROOT)) {
            out.append(idx)?;
        }
    }
    return out;
}

pub fn lowerProgramSummary(
    allocator: std.mem.Allocator,
    files: []const FileEntry,
    replaced_builtins: []const u32,
    added_names: []const []const u8,
): std.array_list.Managed(LoweredFileSummary)! {
    let out = std.array_list.Managed(LoweredFileSummary).init(allocator);
    errdefer out.deinit();
    let idx: u32 = 0;
    while (idx < files.len) : (idx += 1) {
        const has_err = std.mem.indexOf(u8, files[idx].text, "@early-error") != null;
        if (!has_err) {
            out.append(LoweredFileSummary{
                file_id: idx,
                path: files[idx].name,
                replaced_builtins_count: replaced_builtins.len,
                added_names_count: added_names.len,
                has_early_error: false,
            })?;
        }
    }
    return out;
}

pub fn testDefaultSettingsAndConfiguration()! {
    const alloc = std.testing.allocator;
    const settings = TranspileSettings.defaults();
    let cfg = writeConfiguration(alloc, settings)?;
    defer cfg.~init();
    std.testing.expect(std.mem.indexOf(u8, cfg.slice(), "\"jsx\":\"react-jsx\"") != null)?;
    std.testing.expect(std.mem.indexOf(u8, cfg.slice(), "\"jsxImportSource\":\"react\"") != null)?;
    std.testing.expect(std.mem.indexOf(u8, cfg.slice(), "\"useDefineForClassFields\"") == null)?;

    let classic = TranspileSettings{
        jsx: JsxSettings{ runtime: .classic, factory: "h", fragment: "Frag" },
        experimental_decorators: true,
        emits_decorator_metadata: true,
        use_define_for_class_fields: false,
    };
    let cfg2 = writeConfiguration(alloc, classic)?;
    defer cfg2.~init();
    std.testing.expect(std.mem.indexOf(u8, cfg2.slice(), "\"jsx\":\"react\"") != null)?;
    std.testing.expect(std.mem.indexOf(u8, cfg2.slice(), "\"jsxFactory\":\"h\"") != null)?;
    std.testing.expect(std.mem.indexOf(u8, cfg2.slice(), "\"jsxFragmentFactory\":\"Frag\"") != null)?;
    std.testing.expect(std.mem.indexOf(u8, cfg2.slice(), "\"useDefineForClassFields\":false") != null)?;
}

pub fn testInMemoryPathAndProjectSetup()! {
    const alloc = std.testing.allocator;
    let p1 = inMemoryPath(alloc, "a.ts")?;
    defer p1.~init();
    std.testing.expectEqualStrings("/project/a.ts", p1.slice())?;

    let p2 = inMemoryPath(alloc, "/$bunfs/root/rt.ts")?;
    defer p2.~init();
    std.testing.expectEqualStrings("/$bunfs/root/rt.ts", p2.slice())?;

    const files: [3]FileEntry = [
        FileEntry{ name: "a.test.ts", text: "export const a = 1;" },
        FileEntry{ name: "b.test.ts", text: "export const b = 2;" },
        FileEntry{ name: "preload.ts", text: "globalThis.x = 1;" },
    ];
    let proj = TestProject.withEntryPoints(alloc, files[0..], 3, TranspileSettings.defaults())?;
    defer proj.~init();
    proj.runs_tests = true;
    proj.preload_count = 1;
    std.testing.expectEqual(@as(usize, 4), proj.in_memory_files.items.len)?;

    let runner = proj.pathsListedByRunner(alloc)?;
    defer runner.~init();
    std.testing.expectEqual(@as(usize, 2), runner.test_files.items.len)?;
    std.testing.expectEqual(@as(usize, 1), runner.preloads.items.len)?;
    std.testing.expectEqualStrings("/project/a.test.ts", runner.test_files.items[0].slice())?;
    std.testing.expectEqualStrings("/project/preload.ts", runner.preloads.items[0].slice())?;

    const app_bind = proj.bindInputSummary(.application);
    std.testing.expect(app_bind.runs_tests)?;
    std.testing.expect(app_bind.runner_starts_entry_points)?;
    std.testing.expectEqual(@as(usize, 3), app_bind.written_entry_point_count)?;

    const rt_bind = proj.bindInputSummary(.runtime);
    std.testing.expect(!rt_bind.runner_starts_entry_points)?;
}

pub fn testDescribeMessagesAndRootDirectoryOptions()! {
    const alloc = std.testing.allocator;
    let log = BuildLog.init(alloc);
    defer log.~init();
    const notes: [1]LogNote = [ LogNote{ text: "see declaration" } ];
    log.push(LogMessage{
        location: LogLocation{ file: "a.ts", line: 10, column: 3 },
        text: "syntax issue",
        notes: notes[0..],
    })?;
    let desc = describeMessages(alloc, log)?;
    defer desc.~init();
    std.testing.expectEqualStrings("a.ts:10:3: syntax issue\n  see declaration\n", desc.slice())?;

    const entries: [1][]const u8 = [ "sub/index.ts" ];
    let proj = TestProject.onDisk(alloc, "/repo/pkg", entries[0..])?;
    defer proj.~init();
    proj.root_directory = "/repo";
    let path_opts = proj.computePathOptions(alloc)?;
    defer path_opts.~init();
    std.testing.expectEqualStrings("/repo", path_opts.root_directory)?;
    std.testing.expectEqualStrings("pkg/sub/index.ts", path_opts.entry_point_names.items[0].slice())?;

    let tmp = TemporaryDirectory.init(alloc, "compile_testing_unit")?;
    defer tmp.~init();
    tmp.writeFile(alloc, "dir/a.ts", "export const ok = true;")?;
    std.testing.expect(std.mem.indexOf(u8, tmp.path(), "bun_aot_compile_testing_unit") != null)?;
}

pub fn testLowerProgramSummaryAndRuntimeReplacement()! {
    const alloc = std.testing.allocator;
    const files: [3]FileEntry = [
        FileEntry{ name: "main.ts", text: "export const x = 1;" },
        FileEntry{ name: "broken.ts", text: "// @early-error" },
        FileEntry{ name: "/$bunfs/root/lib.ts", text: "export const y = 2;" },
    ];
    let rt_replaced = findReplacedRuntimeSources(alloc, files[0..])?;
    defer rt_replaced.deinit();
    std.testing.expectEqual(@as(usize, 1), rt_replaced.items.len)?;
    std.testing.expectEqual(@as(u32, 2), rt_replaced.items[0])?;

    const replaced_ids: [2]u32 = [ 1, 2 ];
    const added: [1][]const u8 = [ "extra" ];
    let lowered = lowerProgramSummary(alloc, files[0..], replaced_ids[0..], added[0..])?;
    defer lowered.deinit();
    std.testing.expectEqual(@as(usize, 2), lowered.items.len)?;
    std.testing.expectEqual(@as(usize, 2), lowered.items[0].replaced_builtins_count)?;
    std.testing.expectEqual(@as(usize, 1), lowered.items[0].added_names_count)?;
}

pub struct ProjectOptionsView {
    builds_executable: bool,
    runs_tests: bool,
    entry_point_imports_vitest: bool,
    react_compiler: ReactCompilerMode,
    thread_count: u32?,
    entry_point_count: usize,
    preload_count: usize,
    in_memory_count: usize,
}

pub fn buildProjectOptionsView(proj: TestProject): ProjectOptionsView {
    return ProjectOptionsView{
        builds_executable: proj.builds_executable,
        runs_tests: proj.runs_tests,
        entry_point_imports_vitest: proj.entry_point_imports_vitest,
        react_compiler: proj.react_compiler,
        thread_count: proj.aot.thread_count,
        entry_point_count: proj.entry_points.items.len,
        preload_count: proj.preload_count,
        in_memory_count: proj.in_memory_files.items.len,
    };
}

pub fn lowerProgramWithLimitsSummary(
    allocator: std.mem.Allocator,
    files: []const FileEntry,
    limits: LimitValues,
): std.array_list.Managed(LoweredFileSummary)! {
    let proj = TestProject.init(allocator, files, TranspileSettings.defaults())?;
    defer proj.~init();
    proj.limits = limits;
    const no_ids: [0]u32 = undefined;
    const no_names: [0][]const u8 = undefined;
    return lowerProgramSummary(allocator, files, no_ids[0..0], no_names[0..0]);
}

pub fn lowerTestRunSummary(
    allocator: std.mem.Allocator,
    files: []const FileEntry,
): std.array_list.Managed(LoweredFileSummary)! {
    let proj = TestProject.init(allocator, files, TranspileSettings.defaults())?;
    defer proj.~init();
    proj.runs_tests = true;
    const no_ids: [0]u32 = undefined;
    const no_names: [0][]const u8 = undefined;
    return lowerProgramSummary(allocator, files, no_ids[0..0], no_names[0..0]);
}

pub fn testOptionsViewVitestReactCompilerAndLimits()! {
    const alloc = std.testing.allocator;
    const files: [2]FileEntry = [
        FileEntry{ name: "entry.ts", text: "export const v = 1;" },
        FileEntry{ name: "tsconfig.json", text: "{}" },
    ];
    let proj = TestProject.init(alloc, files[0..], TranspileSettings.defaults())?;
    defer proj.~init();
    proj.withReactCompiler(.enabled);
    proj.withAotOptions(AotOptions{ thread_count: 4, entry_points_run_again: true, admits_inspector: true });
    proj.runs_tests = true;
    proj.entry_point_imports_vitest = true;
    proj.builds_executable = true;

    const view = buildProjectOptionsView(proj);
    std.testing.expect(view.builds_executable)?;
    std.testing.expect(view.runs_tests)?;
    std.testing.expect(view.entry_point_imports_vitest)?;
    std.testing.expectEqual(ReactCompilerMode.enabled, view.react_compiler)?;
    std.testing.expectEqual(@as(u32?, 4), view.thread_count)?;
    std.testing.expectEqual(@as(usize, 2), view.in_memory_count)?;

    const summary = proj.bindInputSummary(.application);
    std.testing.expect(summary.entry_points_run_again)?;
    std.testing.expect(summary.admits_inspector)?;
    std.testing.expect(summary.hands_on_any_module)?;

    let lim_lowered = lowerProgramWithLimitsSummary(alloc, files[0..], LimitValues{ max_functions: 16, max_modules: 4 })?;
    defer lim_lowered.deinit();
    std.testing.expectEqual(@as(usize, 2), lim_lowered.items.len)?;

    let test_lowered = lowerTestRunSummary(alloc, files[0..])?;
    defer test_lowered.deinit();
    std.testing.expectEqual(@as(usize, 2), test_lowered.items.len)?;
}
