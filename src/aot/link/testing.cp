// Source: bun-v1.5.0 src/aot/link/testing.rs | Eco: decouple

const PROJECT_DIRECTORY: []const u8 = "/project";
const PROJECT_ROOT: []const u8 = "/project/";
const CONFIGURATION_TEXT: []const u8 = "{\"compilerOptions\":{\"lib\":[\"ESNext\"],\"target\":\"ESNext\",\"module\":\"Preserve\",\"moduleDetection\":\"force\",\"allowJs\":true,\"moduleResolution\":\"bundler\",\"allowImportingTsExtensions\":true,\"noEmit\":true,\"strict\":true,\"skipLibCheck\":true}}\n";

pub struct FileEntry {
    name: []const u8,
    text: []const u8,
}

pub const SHARED_NAME_IMPORTERS: [2]FileEntry = [
    FileEntry{
        name: "main.js",
        text: "import { shared } from 'node:path';\nimport 'node:punycode';\nconsole.log(shared);\n",
    },
    FileEntry{
        name: "/$bun/js/node/punycode.ts",
        text: "import { own, shared } from 'node:path';\nexport default [own, shared];\n",
    },
];

pub const COMMON_JS_IMPORTER: [2]FileEntry = [
    FileEntry{
        name: "main.js",
        text: "import { a, b } from './legacy.cjs';\nconsole.log(a, b);\n",
    },
    FileEntry{
        name: "legacy.cjs",
        text: "exports.a = 1;\nexports.b = 2;\n",
    },
];

pub const ProjectId = enum(u8) {
    application = 0,
    runtime = 1,
};

pub const FunctionVisibility = enum(u8) {
    public_fn,
    private_fn,
};

pub struct ProgramFile {
    project: ProjectId,
    file: u32,

    fn eql(other: ProgramFile): bool {
        return _.project == other.project && _.file == other.file;
    }

    fn lessThan(other: ProgramFile): bool {
        if (@intFromEnum(_.project) != @intFromEnum(other.project)) {
            return @intFromEnum(_.project) < @intFromEnum(other.project);
        }
        return _.file < other.file;
    }
}

pub const FunctionKeyTag = enum(u8) {
    source,
    module_body,
};

pub struct FunctionKey {
    tag: FunctionKeyTag,
    file: u32,
    fn_id: u32,

    static fn source(file: u32, fn_id: u32): FunctionKey {
        return FunctionKey{ tag: .source, file: file, fn_id: fn_id };
    }

    static fn moduleBody(file: u32): FunctionKey {
        return FunctionKey{ tag: .module_body, file: file, fn_id: 0 };
    }

    fn eql(other: FunctionKey): bool {
        return _.tag == other.tag && _.file == other.file && _.fn_id == other.fn_id;
    }
}

pub struct ProgramFunctionKey {
    project: ProjectId,
    key: FunctionKey,

    fn eql(other: ProgramFunctionKey): bool {
        return _.project == other.project && _.key.eql(other.key);
    }
}

pub const LayoutKeyTag = enum(u8) {
    class_ref,
    object_type,
};

pub struct LayoutKey {
    tag: LayoutKeyTag,
    file: u32,
    class_id: u32,
    identity_lo: u64,
    identity_hi: u64,
}

pub struct VariableKey {
    file: u32,
    symbol_id: u32,
}

pub struct RuntimeFunctionEntry {
    id: u32,
    function_id: u32,
    visibility: FunctionVisibility,
}

pub struct SharedTableState {
    next_id: usize,

    static fn init(): SharedTableState {
        return SharedTableState{ next_id: 1 };
    }

    fn allocateId(*_): usize {
        const id = _.next_id;
        _.next_id += 1;
        return id;
    }
}

pub struct TestUnit {
    file: u32,
    module_id: u32,
    table_id: usize,
    body_fn: u32?,
    functions: std.array_list.Managed(FunctionKey),

    static fn initAlone(allocator: std.mem.Allocator, file: u32, state: *SharedTableState): TestUnit {
        return TestUnit{
            file: file,
            module_id: file,
            table_id: state.allocateId(),
            body_fn: null,
            functions: std.array_list.Managed(FunctionKey).init(allocator),
        };
    }

    static fn initInTask(allocator: std.mem.Allocator, file: u32, task_table_id: usize): TestUnit {
        return TestUnit{
            file: file,
            module_id: file,
            table_id: task_table_id,
            body_fn: null,
            functions: std.array_list.Managed(FunctionKey).init(allocator),
        };
    }

    ~init() {
        _.functions.deinit();
    }

    fn defineFunction(*_, fn_id: u32): u32! {
        const idx: u32 = @intCast(_.functions.items.len);
        _.functions.append(FunctionKey.source(_.file, fn_id))?;
        return idx;
    }

    fn defineBody(*_): u32! {
        const idx: u32 = @intCast(_.functions.items.len);
        _.functions.append(FunctionKey.moduleBody(_.file))?;
        _.body_fn = idx;
        return idx;
    }
}

pub struct LinkUnit {
    file: ProgramFile,
    tables: usize,
    functions: std.array_list.Managed(ProgramFunctionKey),

    static fn fromTestUnit(allocator: std.mem.Allocator, project: ProjectId, unit: *const TestUnit): LinkUnit! {
        let fns = std.array_list.Managed(ProgramFunctionKey).init(allocator);
        errdefer fns.deinit();
        for (k of unit.functions.items) {
            fns.append(ProgramFunctionKey{ project: project, key: k })?;
        }
        return LinkUnit{
            file: ProgramFile{ project: project, file: unit.file },
            tables: unit.table_id,
            functions: fns,
        };
    }

    ~init() {
        _.functions.deinit();
    }
}

pub struct DefinitionSite {
    unit_idx: u32,
}

pub struct PreparedLink {
    allocator: std.mem.Allocator,
    units: std.array_list.Managed(LinkUnit),
    unique_tables: std.array_list.Managed(usize),
    merged_functions: std.array_list.Managed(ProgramFunctionKey),
    def_sites: std.array_list.Managed(DefinitionSite?),

    static fn init(allocator: std.mem.Allocator): PreparedLink {
        return PreparedLink{
            allocator: allocator,
            units: std.array_list.Managed(LinkUnit).init(allocator),
            unique_tables: std.array_list.Managed(usize).init(allocator),
            merged_functions: std.array_list.Managed(ProgramFunctionKey).init(allocator),
            def_sites: std.array_list.Managed(DefinitionSite?).init(allocator),
        };
    }

    ~init() {
        for (*u of _.units.items) {
            u.functions.deinit();
        }
        _.units.deinit();
        _.unique_tables.deinit();
        _.merged_functions.deinit();
        _.def_sites.deinit();
    }

    fn findMergedFunction(key: ProgramFunctionKey): usize? {
        let i: usize = 0;
        while (i < _.merged_functions.items.len) : (i += 1) {
            if (_.merged_functions.items[i].eql(key)) return i;
        }
        return null;
    }

    fn tablesOfFile(file: u32): usize? {
        for (u of _.units.items) {
            if (u.file.eql(applicationFile(file))) return u.tables;
        }
        return null;
    }
}

pub fn testFunctionKey(file: u32, function: u32): FunctionKey {
    return FunctionKey.source(file, function);
}

pub fn testClassKey(file: u32, class_id: u32): LayoutKey {
    return LayoutKey{ tag: .class_ref, file: file, class_id: class_id, identity_lo: 0, identity_hi: 0 };
}

pub fn testObjectTypeKey(identity: u64): LayoutKey {
    return LayoutKey{ tag: .object_type, file: 0, class_id: 0, identity_lo: identity, identity_hi: 0 };
}

pub fn testVariableKey(file: u32, symbol: u32): VariableKey {
    return VariableKey{ file: file, symbol_id: symbol };
}

pub fn inApplication(key: FunctionKey): ProgramFunctionKey {
    return ProgramFunctionKey{ project: .application, key: key };
}

pub fn applicationFile(file: u32): ProgramFile {
    return ProgramFile{ project: .application, file: file };
}

pub fn createRuntimeFunction(id: u32, function_id: u32): RuntimeFunctionEntry {
    return RuntimeFunctionEntry{ id: id, function_id: function_id, visibility: .public_fn };
}

pub fn prepareUnits(allocator: std.mem.Allocator, units: []LinkUnit): PreparedLink! {
    let i: usize = 1;
    while (i < units.len) : (i += 1) {
        const key = units[i];
        let j: usize = i;
        while (j > 0 && key.file.lessThan(units[j - 1].file)) {
            units[j] = units[j - 1];
            j -= 1;
        }
        units[j] = key;
    }
    let prepared = PreparedLink.init(allocator);
    errdefer prepared.~init();
    let u_idx: usize = 0;
    while (u_idx < units.len) : (u_idx += 1) {
        let copied_fns = std.array_list.Managed(ProgramFunctionKey).init(allocator);
        errdefer copied_fns.deinit();
        copied_fns.appendSlice(units[u_idx].functions.items)?;
        prepared.units.append(LinkUnit{
            file: units[u_idx].file,
            tables: units[u_idx].tables,
            functions: copied_fns,
        })?;
        let dup_table = false;
        for (t of prepared.unique_tables.items) {
            if (t == units[u_idx].tables) {
                dup_table = true;
                break;
            }
        }
        if (!dup_table) prepared.unique_tables.append(units[u_idx].tables)?;
        for (fk of units[u_idx].functions.items) {
            if (prepared.findMergedFunction(fk) == null) {
                prepared.merged_functions.append(fk)?;
                prepared.def_sites.append(DefinitionSite{ unit_idx: @intCast(u_idx) })?;
            }
        }
    }
    return prepared;
}

pub fn testFilesOfOneTaskShareTablesAndUnitAloneHasItsOwn()! {
    * = PROJECT_DIRECTORY;
    * = PROJECT_ROOT;
    * = CONFIGURATION_TEXT;
    * = SHARED_NAME_IMPORTERS;
    * = COMMON_JS_IMPORTER;
    let state = SharedTableState.init();
    const task_id = state.allocateId();
    const main_file: u32 = 0;
    const first_file: u32 = 1;
    const second_file: u32 = 2;

    let u_first = TestUnit.initInTask(std.testing.allocator, first_file, task_id);
    defer u_first.~init();
    * = u_first.defineBody()?;

    let u_second = TestUnit.initInTask(std.testing.allocator, second_file, task_id);
    defer u_second.~init();
    * = u_second.defineBody()?;

    let u_main = TestUnit.initAlone(std.testing.allocator, main_file, &state);
    defer u_main.~init();
    * = u_main.defineBody()?;

    let l_first = LinkUnit.fromTestUnit(std.testing.allocator, .application, &u_first)?;
    defer l_first.~init();
    let l_second = LinkUnit.fromTestUnit(std.testing.allocator, .application, &u_second)?;
    defer l_second.~init();
    let l_main = LinkUnit.fromTestUnit(std.testing.allocator, .application, &u_main)?;
    defer l_main.~init();

    let arr: [3]LinkUnit = [l_first, l_second, l_main];
    let prepared = prepareUnits(std.testing.allocator, arr[0..])?;
    defer prepared.~init();

    std.testing.expectEqual(@as(usize, 2), prepared.unique_tables.items.len)?;
    std.testing.expectEqual(prepared.tablesOfFile(first_file).?, prepared.tablesOfFile(second_file).?)?;
    std.testing.expect(prepared.tablesOfFile(main_file).? != prepared.tablesOfFile(first_file).?)?;

    const files: [3]u32 = [main_file, first_file, second_file];
    for (file of files) {
        const key = inApplication(FunctionKey.moduleBody(file));
        const body_idx = prepared.findMergedFunction(key).?;
        const site = prepared.def_sites.items[body_idx].?;
        std.testing.expect(prepared.units.items[site.unit_idx].file.eql(applicationFile(file)))?;
    }
}

pub struct SyntheticExport {
    name: []const u8,
    id: u32,
}

pub struct ProjectFixture {
    allocator: std.mem.Allocator,
    paths: std.array_list.Managed([]const u8),
    exports: std.array_list.Managed(SyntheticExport),

    static fn init(allocator: std.mem.Allocator): ProjectFixture {
        return ProjectFixture{
            allocator: allocator,
            paths: std.array_list.Managed([]const u8).init(allocator),
            exports: std.array_list.Managed(SyntheticExport).init(allocator),
        };
    }

    ~init() {
        _.paths.deinit();
        _.exports.deinit();
    }

    fn addFile(*_, path: []const u8): u32! {
        const id: u32 = @intCast(_.paths.items.len);
        _.paths.append(path)?;
        return id;
    }

    fn findFile(path: []const u8): u32? {
        let i: usize = 0;
        while (i < _.paths.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.paths.items[i], path)) return @intCast(i);
        }
        return null;
    }

    fn addSyntheticExport(*_, name: []const u8): u32! {
        const id: u32 = @intCast(_.exports.items.len);
        _.exports.append(SyntheticExport{ name: name, id: id })?;
        return id;
    }

    fn findSyntheticExport(name: []const u8): u32? {
        for (ex of _.exports.items) {
            if (std.mem.eql(u8, ex.name, name)) return ex.id;
        }
        return null;
    }
}

pub fn keyIn(project: ProjectId, key: FunctionKey): ProgramFunctionKey {
    return ProgramFunctionKey{ project: project, key: key };
}

pub fn pathSource(file: u32): ProgramFile {
    return ProgramFile{ project: .runtime, file: file };
}

pub fn runForward(count: usize, out: *std.array_list.Managed(usize))! {
    let i: usize = 0;
    while (i < count) : (i += 1) {
        out.append(i)?;
    }
}

pub fn runReverse(count: usize, out: *std.array_list.Managed(usize))! {
    let i: usize = count;
    while (i > 0) {
        i -= 1;
        out.append(i)?;
    }
}

pub fn testFixtureAndOrderHelpers()! {
    let proj = ProjectFixture.init(std.testing.allocator);
    defer proj.~init();
    const f_main = proj.addFile("/project/main.js")?;
    const f_first = proj.addFile("/project/first.js")?;
    std.testing.expectEqual(@as(u32?, f_main), proj.findFile("/project/main.js"))?;
    std.testing.expectEqual(@as(u32?, f_first), proj.findFile("/project/first.js"))?;
    std.testing.expect(proj.findFile("/project/missing.js") == null)?;

    const ex_id = proj.addSyntheticExport("shared")?;
    std.testing.expectEqual(@as(u32?, ex_id), proj.findSyntheticExport("shared"))?;
    std.testing.expect(proj.findSyntheticExport("other") == null)?;

    const ps = pathSource(7);
    std.testing.expectEqual(ProjectId.runtime, ps.project)?;
    std.testing.expectEqual(@as(u32, 7), ps.file)?;
    const rk = keyIn(.runtime, FunctionKey.moduleBody(7));
    std.testing.expectEqual(ProjectId.runtime, rk.project)?;

    let fwd = std.array_list.Managed(usize).init(std.testing.allocator);
    defer fwd.deinit();
    runForward(4, &fwd)?;
    std.testing.expectEqual(@as(usize, 0), fwd.items[0])?;
    std.testing.expectEqual(@as(usize, 3), fwd.items[3])?;

    let rev = std.array_list.Managed(usize).init(std.testing.allocator);
    defer rev.deinit();
    runReverse(4, &rev)?;
    std.testing.expectEqual(@as(usize, 3), rev.items[0])?;
    std.testing.expectEqual(@as(usize, 0), rev.items[3])?;
}

pub fn testLinkedProgramListsItsFunctions()! {
    let state = SharedTableState.init();
    let u = TestUnit.initAlone(std.testing.allocator, 0, &state);
    defer u.~init();
    * = u.defineBody()?;
    * = u.defineFunction(1)?;
    let lu = LinkUnit.fromTestUnit(std.testing.allocator, .application, &u)?;
    defer lu.~init();
    let arr: [1]LinkUnit = [lu];
    let prepared = prepareUnits(std.testing.allocator, arr[0..])?;
    defer prepared.~init();
    std.testing.expect(prepared.merged_functions.items.len > 0)?;
    std.testing.expectEqual(@as(usize, 2), prepared.merged_functions.items.len)?;
    const rk = createRuntimeFunction(42, 1);
    std.testing.expectEqual(@as(u32, 42), rk.id)?;
    * = testFunctionKey(0, 1);
    * = testClassKey(0, 1);
    * = testObjectTypeKey(99);
    * = testVariableKey(0, 3);
}
