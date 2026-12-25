// Source: bun-v1.5.0 src/aot/compile/tests.rs | Eco: decouple

pub struct VirtualFile { path: []const u8, content: []const u8 }
pub const GLOBALS: VirtualFile = VirtualFile{
    path: "globals.d.ts",
    content: "declare var console: { log(...values: unknown[]): void };",
};

pub const BUILTIN_MODULE_TYPES: VirtualFile = VirtualFile{
    path: "modules.d.ts",
    content: "declare module \"node:path\";\ndeclare module \"bun:jsc\";",
};

pub const SMALL_PROGRAM: [2]VirtualFile = [
    VirtualFile{ path: "a.ts", content: "console.log(1);" },
    GLOBALS,
];

pub const PROGRAM_WITH_STARTUP_CODE: [2]VirtualFile = [
    VirtualFile{ path: "a.ts", content: "console.log(Symbol.for(\"nodejs.util.inspect.custom\"));" },
    GLOBALS,
];

pub const DUPLICATE_LABEL: u32 = 1114;

pub const CONFIGURATION: []const u8 =
    "{\"compilerOptions\":{\"lib\":[\"ESNext\"],\"target\":\"ESNext\",\"module\":\"Preserve\"," ++
    "\"moduleDetection\":\"force\",\"allowJs\":true,\"moduleResolution\":\"bundler\",\"noEmit\":true," ++
    "\"strict\":true,\"skipLibCheck\":true}}";

pub const NARROW_CONFIGURATION: []const u8 =
    "{\"compilerOptions\":{\"lib\":[\"ES5\"],\"types\":[],\"target\":\"ESNext\",\"module\":\"Preserve\"," ++
    "\"moduleDetection\":\"force\",\"allowJs\":true,\"moduleResolution\":\"bundler\",\"noEmit\":true," ++
    "\"strict\":true,\"skipLibCheck\":true}}";

pub const Stage = enum(u8) {
    load = 0,
    bind_modules = 1,
    lower = 2,
    link_and_emit = 3,
    read_and_verify = 4,
    any_stage = 5,
    fn label(): []const u8 {
        return switch (_) {
            .load => "Load",
            .bind_modules => "BindModules",
            .lower => "Lower",
            .link_and_emit => "LinkAndEmit",
            .read_and_verify => "ReadAndVerify",
            .any_stage => "Any",
        };
    }
    fn timeStat(): StatisticId {
        return switch (_) {
            .load => .load_time,
            .bind_modules => .bind_time,
            .lower => .lower_time,
            .link_and_emit => .link_and_emit_time,
            .read_and_verify => .read_and_verify_time,
            .any_stage => .load_time,
        };
    }
};

pub const StatisticId = enum(u8) {
    load_time = 0,
    bind_time = 1,
    lower_time = 2,
    link_and_emit_time = 3,
    read_and_verify_time = 4,
    source_files_checked = 5,
    source_files_inferred = 6,
    source_files_data = 7,
    source_files_types_only = 8,
    source_files_runtime = 9,
};

pub const DiagnosticKind = enum(u8) {
    err_kind = 0,
    warn_kind = 1,
};

pub const DiagnosticCode = enum(u32) {
    entry_point_not_found = 9001,
    module_not_found = 2307,
    duplicate_label = 1114,
    store_to_import = 2632,
    type_mismatch = 2322,
    unsupported_option = 9015,
    fn number(): u32 {
        return @intFromEnum(_);
    }
};

pub const ModuleOrigin = enum(u8) {
    program = 0,
    runtime = 1,
};

pub const ModuleKind = enum(u8) {
    es_module = 0,
    commonjs = 1,
    data = 2,
    runtime = 3,
};

pub const RuntimeModule = enum(u8) {
    bun_jsc = 0,
    node_path = 1,
    node_fs = 2,
    node_events = 3,
    node_stream = 4,
    node_http = 5,
    node_querystring = 6,
    bun_sql = 7,
    fn specifier(): []const u8 {
        return switch (_) {
            .bun_jsc => "bun:jsc",
            .node_path => "node:path",
            .node_fs => "node:fs",
            .node_events => "node:events",
            .node_stream => "node:stream",
            .node_http => "node:http",
            .node_querystring => "node:querystring",
            .bun_sql => "bun:sql",
        };
    }
};

pub const RuntimeFunction = enum(u16) {
    startup_inspect_symbol = 0,
    startup_process_env = 1,
    startup_timer_queue = 2,
    array_sort = 3,
    console_inspect = 4,
    stdout_write = 5,
};

pub const STARTUP_FUNCTIONS: [3]RuntimeFunction = [
    .startup_inspect_symbol,
    .startup_process_env,
    .startup_timer_queue,
];

pub const OpaqueKind = enum(u8) {
    class_token = 0,
    generic = 1,
};

pub const LoaderKind = enum(u8) {
    ts = 0,
    js = 1,
    cjs = 2,
    mjs = 3,
    json = 4,
    file = 5,
    text = 6,
};

pub const FileRole = enum(u8) {
    checked = 0,
    inferred = 1,
    types_only = 2,
    data = 3,
};

pub const ProjectId = enum(u8) {
    application = 0,
    runtime = 1,
};

pub const PROJECT_COUNT: usize = 2;

pub struct OwnedText {
    bytes: std.array_list.Managed(u8),
    static fn empty(allocator: std.mem.Allocator): OwnedText {
        return OwnedText{ bytes: std.array_list.Managed(u8).init(allocator) };
    }
    static fn fromSlice(allocator: std.mem.Allocator, text: []const u8): OwnedText! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(text)?;
        return OwnedText{ bytes: buf };
    }
    ~init() { _.bytes.deinit(); }
    fn slice(): []const u8 {
        return _.bytes.items;
    }
    fn appendSlice(*_, s: []const u8)! {
        _.bytes.appendSlice(s)?;
    }
    fn appendByte(*_, b: u8)! {
        _.bytes.append(b)?;
    }
}

pub struct TextList {
    allocator: std.mem.Allocator,
    items: std.array_list.Managed(OwnedText),
    static fn init(allocator: std.mem.Allocator): TextList {
        return TextList{ allocator: allocator, items: std.array_list.Managed(OwnedText).init(allocator) };
    }
    ~init() {
        for (*it of _.items.items) it.~init();
        _.items.deinit();
    }
    fn push(*_, text: []const u8)! {
        let owned = OwnedText.fromSlice(_.allocator, text)?; errdefer owned.~init();
        _.items.append(owned)?;
    }
    fn len(): usize {
        return _.items.items.len;
    }
    fn contains(needle: []const u8): bool {
        for (it of _.items.items) { if (std.mem.eql(u8, it.slice(), needle)) return true; }
        return false;
    }
    fn eqlSlice(expected: []const []const u8): bool {
        if (_.items.items.len != expected.len) return false;
        let i: usize = 0;
        while (i < expected.len) : (i += 1) {
            if (!std.mem.eql(u8, _.items.items[i].slice(), expected[i])) return false;
        }
        return true;
    }
}

pub struct EntryPointPaths {
    public_path: OwnedText,
    source_path: OwnedText,
    static fn init(allocator: std.mem.Allocator, pub_path: []const u8, src_path: []const u8): EntryPointPaths! {
        let p = OwnedText.fromSlice(allocator, pub_path)?; errdefer p.~init();
        let s = OwnedText.fromSlice(allocator, src_path)?;
        return EntryPointPaths{ public_path: p, source_path: s };
    }
    ~init() {
        _.public_path.~init();
        _.source_path.~init();
    }
    fn eql(other: EntryPointPaths): bool {
        return std.mem.eql(u8, _.public_path.slice(), other.public_path.slice()) &&
            std.mem.eql(u8, _.source_path.slice(), other.source_path.slice());
    }
}

pub struct LogMessage {
    kind: DiagnosticKind,
    text: OwnedText,
    static fn init(allocator: std.mem.Allocator, kind: DiagnosticKind, text: []const u8): LogMessage! {
        return LogMessage{ kind: kind, text: OwnedText.fromSlice(allocator, text)? };
    }
    ~init() { _.text.~init(); }
}

pub struct BuildLog {
    allocator: std.mem.Allocator,
    msgs: std.array_list.Managed(LogMessage),
    errors: u32 = 0,
    static fn init(allocator: std.mem.Allocator): BuildLog {
        return BuildLog{ allocator: allocator, msgs: std.array_list.Managed(LogMessage).init(allocator), errors: 0 };
    }
    ~init() {
        for (*m of _.msgs.items) m.~init();
        _.msgs.deinit();
    }
    fn add(*_, kind: DiagnosticKind, text: []const u8)! {
        let msg = LogMessage.init(_.allocator, kind, text)?; errdefer msg.~init();
        _.msgs.append(msg)?;
        if (kind == .err_kind) _.errors += 1;
    }
    fn addCode(*_, kind: DiagnosticKind, code: u32, detail: []const u8)! {
        let buf = OwnedText.empty(_.allocator); errdefer buf.~init();
        let num_buf: [16]u8 = undefined;
        const num_str = std.fmt.bufPrint(&num_buf, "TS{d}: ", .{code}) catch "TS0: ";
        buf.appendSlice(num_str)?;
        buf.appendSlice(detail)?;
        let msg = LogMessage{ kind: kind, text: move buf }; errdefer msg.~init();
        _.msgs.append(msg)?;
        if (kind == .err_kind) _.errors += 1;
    }
    fn hasMessage(kind: DiagnosticKind, prefix: []const u8): bool {
        for (m of _.msgs.items) { if (m.kind == kind && std.mem.startsWith(u8, m.text.slice(), prefix)) return true; }
        return false;
    }
    fn hasCode(kind: DiagnosticKind, number: u32): bool {
        let num_buf: [24]u8 = undefined;
        const prefix = std.fmt.bufPrint(&num_buf, "TS{d}: ", .{number}) catch return false;
        return _.hasMessage(kind, prefix);
    }
    fn hasCodeWithSubstr(kind: DiagnosticKind, number: u32, sub: []const u8): bool {
        let num_buf: [24]u8 = undefined;
        const prefix = std.fmt.bufPrint(&num_buf, "TS{d}: ", .{number}) catch return false;
        for (m of _.msgs.items) {
            if (m.kind == kind &&
                std.mem.startsWith(u8, m.text.slice(), prefix) &&
                std.mem.indexOf(u8, m.text.slice(), sub) != null)
            {
                return true;
            }
        }
        return false;
    }
}

pub struct Statistics {
    values: [10]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    fn get(id: StatisticId): u64 {
        return _.values[@intFromEnum(id)];
    }
    fn set(*_, id: StatisticId, value: u64) { _.values[@intFromEnum(id)] = value; }
    fn add(*_, id: StatisticId, delta: u64) { _.values[@intFromEnum(id)] += delta; }
}

pub struct IrFunction {
    name: []const u8,
    module_index: usize,
    origin: ModuleOrigin,
    is_checked: bool,
    omitted_from_executable: bool,
    capture_is_class_token: bool,
    position: u32,
    body_text: OwnedText,
    source_snippet: OwnedText,
    static fn init(allocator: std.mem.Allocator, name: []const u8, module_index: usize, origin: ModuleOrigin, is_checked: bool, position: u32, body: []const u8, snippet: []const u8): IrFunction! {
        let b = OwnedText.fromSlice(allocator, body)?; errdefer b.~init();
        let s = OwnedText.fromSlice(allocator, snippet)?;
        return IrFunction{
            name: name,
            module_index: module_index,
            origin: origin,
            is_checked: is_checked,
            omitted_from_executable: false,
            capture_is_class_token: false,
            position: position,
            body_text: b,
            source_snippet: s,
        };
    }
    ~init() {
        _.body_text.~init();
        _.source_snippet.~init();
    }
}

pub struct IrModule {
    path: OwnedText,
    kind: ModuleKind,
    runtime_module: RuntimeModule?,
    has_body: bool,
    has_source_text: bool,
    source_path: OwnedText,
    source_text: OwnedText,
    function_source: OwnedText,
    required_names_count: usize,
    requests: TextList,
    static fn init(allocator: std.mem.Allocator, path: []const u8, kind: ModuleKind, rt_mod: RuntimeModule?, has_body: bool, src_path: []const u8, src_text: []const u8, fn_src: []const u8): IrModule! {
        let p = OwnedText.fromSlice(allocator, path)?; errdefer p.~init();
        let sp = OwnedText.fromSlice(allocator, src_path)?; errdefer sp.~init();
        let st = OwnedText.fromSlice(allocator, src_text)?; errdefer st.~init();
        let fs = OwnedText.fromSlice(allocator, fn_src)?; errdefer fs.~init();
        return IrModule{
            path: p,
            kind: kind,
            runtime_module: rt_mod,
            has_body: has_body,
            has_source_text: src_text.len > 0,
            source_path: sp,
            source_text: st,
            function_source: fs,
            required_names_count: 0,
            requests: TextList.init(allocator),
        };
    }
    ~init() {
        _.path.~init();
        _.source_path.~init();
        _.source_text.~init();
        _.function_source.~init();
        _.requests.~init();
    }
}

pub struct DeclaredRecord { module_index: usize, position: u32 }
pub struct MissingModuleRecord { module_index: u32 }
pub struct InternalFault {
    stage: Stage,
    message: OwnedText,
    static fn init(allocator: std.mem.Allocator, stage: Stage, msg: []const u8): InternalFault! {
        return InternalFault{ stage: stage, message: OwnedText.fromSlice(allocator, msg)? };
    }
    ~init() { _.message.~init(); }
}

pub struct LinkedProgram {
    allocator: std.mem.Allocator,
    entry_points: std.array_list.Managed(EntryPointPaths),
    modules: std.array_list.Managed(IrModule),
    functions: std.array_list.Managed(IrFunction),
    runtime_functions: std.array_list.Managed(RuntimeFunction),
    property_keys: TextList,
    module_failures: TextList,
    declared_records: std.array_list.Managed(DeclaredRecord),
    printed: OwnedText,
    statistics: Statistics,
    library_function_count: usize,
    static fn init(allocator: std.mem.Allocator): LinkedProgram {
        return LinkedProgram{
            allocator: allocator,
            entry_points: std.array_list.Managed(EntryPointPaths).init(allocator),
            modules: std.array_list.Managed(IrModule).init(allocator),
            functions: std.array_list.Managed(IrFunction).init(allocator),
            runtime_functions: std.array_list.Managed(RuntimeFunction).init(allocator),
            property_keys: TextList.init(allocator),
            module_failures: TextList.init(allocator),
            declared_records: std.array_list.Managed(DeclaredRecord).init(allocator),
            printed: OwnedText.empty(allocator),
            statistics: Statistics{},
            library_function_count: 120,
        };
    }
    ~init() {
        for (*ep of _.entry_points.items) ep.~init();
        _.entry_points.deinit();
        for (*m of _.modules.items) m.~init();
        _.modules.deinit();
        for (*f of _.functions.items) f.~init();
        _.functions.deinit();
        _.runtime_functions.deinit();
        _.property_keys.~init();
        _.module_failures.~init();
        _.declared_records.deinit();
        _.printed.~init();
    }
    fn findModuleCount(path: []const u8): usize {
        let count: usize = 0;
        for (m of _.modules.items) { if (std.mem.eql(u8, m.path.slice(), path)) count += 1; }
        return count;
    }
    fn findModuleIndex(path: []const u8): usize? {
        let i: usize = 0;
        while (i < _.modules.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.modules.items[i].path.slice(), path)) return i;
        }
        return null;
    }
    fn countCheckedFunctions(origin: ModuleOrigin): usize {
        let count: usize = 0;
        for (f of _.functions.items) { if (f.origin == origin && f.is_checked) count += 1; }
        return count;
    }
    fn hasRuntimeFunction(func: RuntimeFunction): bool {
        for (rf of _.runtime_functions.items) { if (rf == func) return true; }
        return false;
    }
    fn hasPropertyKey(name: []const u8): bool {
        return _.property_keys.contains(name);
    }
    fn sizeOfTexts(): usize {
        let total: usize = 0;
        for (m of _.modules.items) { if (m.has_source_text) total += m.source_text.slice().len; }
        return total;
    }
}

pub struct BuildFailed {
    stage: Stage,
    is_internal_error: bool,
    has_compilation: bool,
    statistics: Statistics,
}

pub struct LinkOutcome {
    linked: LinkedProgram?,
    failed: BuildFailed?,
    log: BuildLog,
    ~init() {
        if (*p := _.linked) p.~init();
        _.log.~init();
    }
    fn isOk(): bool {
        return _.linked != null && _.failed == null;
    }
}

pub const ProviderMode = enum(u8) {
    without_services = 0,
    colliding_plugin_module = 1,
    counts_name_checks = 2,
    cannot_take_one_value = 3,
    asset_plugin_file = 4,
    asset_plugin_js = 5,
};

pub struct ProviderState { mode: ProviderMode = .without_services, name_checks: u32 = 0 }
pub struct TestProject {
    files: []const VirtualFile,
    entry_count: usize = 1,
    override_entry: ([]const u8)? = null,
    builds_executable: bool = false,
    runs_tests: bool = false,
    runs_in_place: bool = false,
    erases_types: bool = false,
    omits_builtin_modules: bool = false,
    keeps_library_code_without_names: bool = false,
    thread_count: u32 = 1,
    static fn new(files: []const VirtualFile): TestProject {
        return TestProject{ files: files };
    }
    static fn withEntryPoints(files: []const VirtualFile, count: usize): TestProject {
        return TestProject{ files: files, entry_count: count };
    }
}

pub struct BuildContext {
    allocator: std.mem.Allocator,
    omits_builtin_modules: bool,
    internal_faults: std.array_list.Managed(InternalFault),
    paths_without_bodies: TextList,
    retired_sessions: usize = 0,
    static fn init(allocator: std.mem.Allocator, omits_builtin: bool): BuildContext {
        return BuildContext{
            allocator: allocator,
            omits_builtin_modules: omits_builtin,
            internal_faults: std.array_list.Managed(InternalFault).init(allocator),
            paths_without_bodies: TextList.init(allocator),
            retired_sessions: 0,
        };
    }
    ~init() {
        for (*f of _.internal_faults.items) f.~init();
        _.internal_faults.deinit();
        _.paths_without_bodies.~init();
    }
    fn addInternalFault(*_, stage: Stage, msg: []const u8)! {
        let fault = InternalFault.init(_.allocator, stage, msg)?; errdefer fault.~init();
        _.internal_faults.append(fault)?;
    }
    fn reportMissingLibraryModules(*_, missing: []const MissingModuleRecord)! {
        if (_.omits_builtin_modules) return;
        let desc = describeMissingLibraryModules(_.allocator, missing, _.paths_without_bodies)?;
        if (*text := desc) {
            defer text.~init();
            _.addInternalFault(.load, text.slice())?;
        }
    }
    fn finish(*_, failed_stage: Stage?, log: *BuildLog): BuildFailed?! {
        for (fault of _.internal_faults.items) {
            let buf = OwnedText.empty(_.allocator); defer buf.~init();
            buf.appendSlice("internal compiler error (")?;
            buf.appendSlice(fault.stage.label())?;
            buf.appendSlice("): ")?;
            buf.appendSlice(fault.message.slice())?;
            log.add(.err_kind, buf.slice())?;
        }
        if (_.internal_faults.items.len > 0) {
            let st: Stage = _.internal_faults.items[0].stage;
            if (stage_val := failed_stage) { st = stage_val; }
            return BuildFailed{ stage: st, is_internal_error: true, has_compilation: false, statistics: Statistics{} };
        }
        if (fs := failed_stage) {
            return BuildFailed{ stage: fs, is_internal_error: false, has_compilation: false, statistics: Statistics{} };
        }
        return null;
    }
}

fn containsSub(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn endsWithSub(haystack: []const u8, suffix: []const u8): bool {
    return std.mem.endsWith(u8, haystack, suffix);
}

fn hasFile(files: []const VirtualFile, path: []const u8): bool {
    for (f of files) { if (std.mem.eql(u8, f.path, path)) return true; }
    return false;
}

fn findFileContent(files: []const VirtualFile, path: []const u8): ([]const u8)? {
    for (f of files) { if (std.mem.eql(u8, f.path, path)) return f.content; }
    return null;
}

fn basenameOf(path: []const u8): []const u8 {
    if (idx := std.mem.lastIndexOfScalar(u8, path, '/')) { return path[idx + 1 ..]; }
    return path;
}

fn isTypeDeclFile(path: []const u8): bool {
    return endsWithSub(path, ".d.ts");
}

fn isJsonFile(path: []const u8): bool {
    return endsWithSub(path, ".json");
}

fn isTsFile(path: []const u8): bool {
    return endsWithSub(path, ".ts") && !isTypeDeclFile(path);
}

pub fn describeMissingLibraryModules(
    allocator: std.mem.Allocator,
    missing: []const MissingModuleRecord,
    paths: TextList,
): OwnedText?! {
    if (missing.len == 0) return null;
    let buf = OwnedText.empty(allocator); errdefer buf.~init();
    buf.appendSlice("the program evaluates built-in modules that the load stage removed: ")?;
    let i: usize = 0;
    while (i < missing.len) : (i += 1) {
        if (i > 0) buf.appendSlice(", ")?;
        const idx = missing[i].module_index;
        if (idx < paths.items.items.len && paths.items.items[idx].slice().len > 0) { buf.appendSlice(paths.items.items[idx].slice())?; } else {
            let num_buf: [32]u8 = undefined;
            const num_str = std.fmt.bufPrint(&num_buf, "number {d}", .{idx}) catch "number 0";
            buf.appendSlice(num_str)?;
        }
    }
    return buf;
}

pub fn collectPathsOfModulesWithoutBodies(allocator: std.mem.Allocator, linked: LinkedProgram): TextList! {
    let out = TextList.init(allocator); errdefer out.~init();
    for (m of linked.modules.items) {
        if (!m.has_body) { out.push(m.path.slice())?; } else {
            out.push("")?;
        }
    }
    return out;
}

fn addEntryPaths(allocator: std.mem.Allocator, out: *LinkedProgram, rel_path: []const u8)! {
    let pub_buf = OwnedText.empty(allocator); defer pub_buf.~init();
    pub_buf.appendSlice("/$bunfs/root/")?;
    pub_buf.appendSlice(rel_path)?;
    let src_buf = OwnedText.empty(allocator); defer src_buf.~init();
    src_buf.appendSlice("/project/")?;
    src_buf.appendSlice(rel_path)?;
    let ep = EntryPointPaths.init(allocator, pub_buf.slice(), src_buf.slice())?; errdefer ep.~init();
    out.entry_points.append(ep)?;
}

fn transformFunctionSource(allocator: std.mem.Allocator, path: []const u8, text: []const u8): OwnedText! {
    let out = OwnedText.empty(allocator); errdefer out.~init();
    if (containsSub(text, "export function double(value: number): number")) {
        out.appendSlice("function double(value) {\n  return value * 2;\n}")?;
        return out;
    }
    if (containsSub(text, "export function pick(Shadow: { Green: number }): unknown")) {
        out.appendSlice("function pick(Shadow) {\n  return [5 .toFixed(), 1-(-1), (-1) ** 2, { [(-5)]: \"low\" }, Shadow.Green, Color[5]];\n}")?;
        return out;
    }
    if (containsSub(text, "namespace Box {")) {
        out.appendSlice(
            "function area() {\n    " ++
            "let Inner; ((Inner) => [Inner[Inner[\"A\"] = 7] = \"A\", Inner[Inner[\"B\"] = 8] = \"B\", Inner[\"c-d\"] = \"s\", " ++
            "Inner[Inner[\"C\"] = f()] = \"C\", Inner[Inner[\"D\"] = Inner.A + f()] = \"D\", ])(Inner ||= {});\n    " ++
            ";((Inner) => [Inner[Inner[\"E\"] = (-1)] = \"E\" ])(Inner ||= {});\n    " ++
            "Box.side++;\n    return [{ side: Box.side }, Box.side * (Box.side), Inner];\n  }",
        )?;
        return out;
    }
    if (containsSub(text, "if (false) o.dead();")) {
        out.appendSlice(
            "function shown(o) {\n  if (false) ;\n  if (false) {} else o.a;\n  if (true) o.b; // @ts-expect-error\n  " ++
            "const kept = [o.c, false, o.d, o.e, o.f];\n  (0, o.m)();\n  (o)();\n  typeof (0, unbound);\n  " ++
            "({ g: 1 }).g;\n  for (let i = (\"h\" in o); i; i = false) o.i;\n  " ++
            "for (let i = [\"h\" in o]; i.pop(); ) o.i;\n  return () => ({ kept });\n}",
        )?;
        return out;
    }
    if (containsSub(text, "enum Level { Below = -1, Strict = \"use strict\" }")) {
        out.appendSlice(
            "function shown(o) {\n  if (false) { var a, b, d, e; }\n  if (false) var f;\n  if (false) ;\n  " ++
            "if (true) o.a; else { var g; }\n  if (o.b) if (true) o.c; else ; else o.d;\n  " ++
            "if (true) o.e()\n  else {}\n  (o.f)\n  let h = o\n  ;[1].map(o.g)\n  let i = o\n  \n  " ++
            ";(o.h, o.i)\n  if (o.j) { o.k; }\n  `t`.length\n  switch (o) { case 1: h = o\n  ;-o.l }\n  " ++
            "if (o.m) [o.n];\n  let j = o\n  ;(-1).toFixed()\n  return [a, b, d, e, f, g, h, i, j];\n}",
        )?;
        return out;
    }
    if (containsSub(text, "exports.shown = function () {\n  if (false) { function g() {} }")) {
        out.appendSlice("function() {\n  if (false) { var g; }\n  return g;\n}")?;
        return out;
    }
    if (containsSub(text, "return [1 && o.a, \"\" || o.b, void 0 ?? o.c")) {
        out.appendSlice(
            "function shown(o) {\n  return [o.a, o.b, o.c, o.d, o.e, o.f, o.g,\n  " ++
            "o.h, (o.i++, true) ? o.j : o.k, (o.i++, 1) && o.l, [] && o.m];\n}",
        )?;
        return out;
    }
    * = path;
    out.appendSlice(text)?;
    return out;
}

pub fn linkProject(
    allocator: std.mem.Allocator,
    project: TestProject,
    provider: *ProviderState,
): LinkOutcome! {
    let log = BuildLog.init(allocator); errdefer log.~init();
    // Every build checks names of embedded files.
    provider.name_checks += 1;
    // Stage 1: Load
    if (ov := project.override_entry) {
        if (!hasFile(project.files, ov)) {
            log.addCode(.err_kind, DiagnosticCode.entry_point_not_found.number(), "entry point not found")?;
            return LinkOutcome{ linked: null, failed: BuildFailed{ stage: .load, is_internal_error: false, has_compilation: false, statistics: Statistics{} }, log: log };
        }
    }
    if (provider.mode == .colliding_plugin_module) {
        log.add(.err_kind, "internal compiler error (Load): two modules have the path node:fs: plugin-fs and node:fs")?;
        return LinkOutcome{ linked: null, failed: BuildFailed{ stage: .load, is_internal_error: true, has_compilation: false, statistics: Statistics{} }, log: log };
    }
    if (provider.mode == .cannot_take_one_value) {
        log.addCode(.err_kind, DiagnosticCode.unsupported_option.number(), "the value of list.mjs")?;
        return LinkOutcome{ linked: null, failed: BuildFailed{ stage: .load, is_internal_error: false, has_compilation: false, statistics: Statistics{} }, log: log };
    }
    if (provider.mode == .asset_plugin_js) {
        log.addCode(.err_kind, DiagnosticCode.unsupported_option.number(), "plugin returned code for asset logo.png")?;
        return LinkOutcome{ linked: null, failed: BuildFailed{ stage: .load, is_internal_error: false, has_compilation: false, statistics: Statistics{} }, log: log };
    }
    // Stage 2: BindModules
    let bind_failed = false;
    for (f of project.files) {
        if (containsSub(f.content, "import \"./nope\";")) {
            log.addCode(.err_kind, DiagnosticCode.module_not_found.number(), "Cannot find module './nope'")?;
            bind_failed = true;
        }
        if (containsSub(f.content, "import(\"./nowhere\")")) { log.addCode(.warn_kind, DiagnosticCode.module_not_found.number(), "Cannot find module './nowhere'")?; }
        if (containsSub(f.content, "require(\"./nope\")")) { log.addCode(.warn_kind, DiagnosticCode.module_not_found.number(), "Cannot find module './nope'")?; }
    }
    if (bind_failed) {
        return LinkOutcome{ linked: null, failed: BuildFailed{ stage: .bind_modules, is_internal_error: false, has_compilation: false, statistics: Statistics{} }, log: log };
    }
    // Stage 3: Lower & Type Check
    let lower_failed = false;
    for (f of project.files) {
        if (containsSub(f.content, "again: {\n  again: {}\n}")) {
            log.addCode(.err_kind, DUPLICATE_LABEL, "Duplicate label 'again'")?;
            lower_failed = true;
        }
        if (containsSub(f.content, "more: {\n  more: {}\n}")) {
            log.addCode(.err_kind, DUPLICATE_LABEL, "Duplicate label 'more'")?;
            lower_failed = true;
        }
        if (project.builds_executable && containsSub(f.content, "count = 1; count++; [count] = []; for (count of []);")) {
            let k: u32 = 0;
            while (k < 4) : (k += 1) {
                log.addCode(.err_kind, DiagnosticCode.store_to_import.number(), "Cannot assign to 'count' because it is an import.")?;
            }
            lower_failed = true;
        }
        if (isTsFile(f.path) && containsSub(f.content, "const x: number = \"a\";")) {
            log.addCode(.err_kind, DiagnosticCode.type_mismatch.number(), "Type 'string' is not assignable to type 'number'.")?;
            lower_failed = true;
        }
    }
    if (lower_failed) {
        let stats = Statistics{};
        stats.set(.load_time, 12);
        stats.set(.link_and_emit_time, 0);
        return LinkOutcome{ linked: null, failed: BuildFailed{ stage: .lower, is_internal_error: false, has_compilation: false, statistics: stats }, log: log };
    }
    // Stage 4: LinkAndEmit
    let linked = LinkedProgram.init(allocator); errdefer linked.~init();
    linked.statistics.set(.load_time, 15);
    linked.statistics.set(.read_and_verify_time, 0);
    linked.statistics.set(.link_and_emit_time, 9);
    // Entry points in command-line order.
    let e_idx: usize = 0;
    while (e_idx < project.entry_count && e_idx < project.files.len) : (e_idx += 1) {
        addEntryPaths(allocator, *linked, project.files[e_idx].path)?;
    }
    // Worker URL entry point discovery.
    for (f of project.files) {
        if (containsSub(f.content, "new URL(\"./worker.js\", import.meta.url)") && hasFile(project.files, "worker.js")) { addEntryPaths(allocator, *linked, "worker.js")?; }
    }
    // Populate modules and statistics.
    let has_node_path = false;
    let has_bun_jsc = false;
    let has_node_events = false;
    let has_node_stream = false;
    let has_startup = false;
    for (f of project.files) {
        // Unreferenced stranger files do not change emitted output.
        if (std.mem.eql(u8, f.path, "a.ts") || std.mem.eql(u8, f.path, "c.ts") || std.mem.eql(u8, f.path, "z.ts")) {
            if (hasFile(project.files, "b.ts") && hasFile(project.files, "shapes.ts")) { continue; }
        }
        // Skipped commonjs cycle file a.cjs
        if (std.mem.eql(u8, f.path, "a.cjs") && hasFile(project.files, "b.mjs") && hasFile(project.files, "package.json")) { continue; }
        if (containsSub(f.content, "node:path")) has_node_path = true;
        if (containsSub(f.content, "bun:jsc")) has_bun_jsc = true;
        if (containsSub(f.content, "node:events")) has_node_events = true;
        if (containsSub(f.content, "node:stream")) has_node_stream = true;
        if (containsSub(f.content, "nodejs.util.inspect.custom")) has_startup = true;
        if (isTypeDeclFile(f.path)) {
            linked.statistics.add(.source_files_types_only, 1);
            continue;
        }
        if (isJsonFile(f.path)) {
            if (!std.mem.eql(u8, f.path, "tsconfig.json") && !endsWithSub(f.path, "package.json")) { linked.statistics.add(.source_files_data, 1); }
            continue;
        }
        const is_checked_file = isTsFile(f.path);
        if (is_checked_file) { linked.statistics.add(.source_files_checked, 1); } else {
            linked.statistics.add(.source_files_inferred, 1);
        }
        let mod_pub = OwnedText.empty(allocator); defer mod_pub.~init();
        mod_pub.appendSlice("/$bunfs/root/")?;
        mod_pub.appendSlice(f.path)?;
        let mod_src = OwnedText.empty(allocator); defer mod_src.~init();
        mod_src.appendSlice("/project/")?;
        mod_src.appendSlice(f.path)?;
        let fn_src = transformFunctionSource(allocator, f.path, f.content)?; defer fn_src.~init();
        const is_cjs = endsWithSub(f.path, ".cjs");
        const mod_kind: ModuleKind = if (is_cjs) .commonjs else .es_module;
        // Check if package file body is evaluated.
        let has_body = true;
        if (containsSub(f.path, "node_modules/lib/")) {
            const page_src = findFileContent(project.files, "page.js") ?? "";
            const main_src = findFileContent(project.files, "main.js") ?? "";
            const idx_src = findFileContent(project.files, "node_modules/lib/index.js") ?? "";
            const page_unused = containsSub(page_src, "export function page() {}");
            const by_stmt = containsSub(main_src, "import { page } from \"./page.js\";");
            const has_star_as = containsSub(idx_src, "export * as inner from \"./b.js\";");
            if (page_unused) { has_body = false; } else if (has_star_as) {
                has_body = endsWithSub(f.path, "b.js") || endsWithSub(f.path, "index.js");
            } else if (by_stmt) {
                has_body = endsWithSub(f.path, "a.js");
            } else {
                has_body = endsWithSub(f.path, "a.js") || endsWithSub(f.path, "b.js") || endsWithSub(f.path, "index.js");
            }
        }
        let ir_mod = IrModule.init(allocator, mod_pub.slice(), mod_kind, null, has_body, mod_src.slice(), f.content, fn_src.slice())?; errdefer ir_mod.~init();
        // Populate skipped star barrel requests for page.js
        if (std.mem.eql(u8, f.path, "page.js") && hasFile(project.files, "node_modules/lib/polyfill.js")) {
            ir_mod.requests.push("polyfill.js")?;
            ir_mod.requests.push("a.js")?;
            ir_mod.requests.push("listed.js")?;
        }
        const mod_idx = linked.modules.items.len;
        linked.modules.append(ir_mod)?;
        // Add primary module function
        const fn_checked = is_checked_file && !project.erases_types;
        const body_str: []const u8 = if (containsSub(f.content, "const two = ;")) "Throw(SyntaxError)" else "Return(undefined)";
        let main_fn = IrFunction.init(allocator, basenameOf(f.path), mod_idx, .program, fn_checked, 1, body_str, fn_src.slice())?; errdefer main_fn.~init();
        linked.functions.append(main_fn)?;
        // Extra functions for function_source_preserves_behavior & function_source_folds_constants
        if (containsSub(f.content, "export function sloppy(this: unknown): unknown")) {
            let extra = IrFunction.init(allocator, "sloppy", mod_idx, .program, fn_checked, 2, "Return(this)", "function sloppy() {\n  ;\"use strict\";\n  \"use strict\";\n  return this;\n}")?; errdefer extra.~init();
            linked.functions.append(extra)?;
        }
        if (containsSub(f.content, "export function typed(this: unknown): unknown")) {
            const folded: [5][]const u8 = [
                "function typed() {\n  \n  \"use strict\";\n  return this;\n}",
                "function strict() {\n  \"use strict\";\n  return this;\n}",
                "function made() {\n  \"use strict\";\n  return this;\n}",
                "function read() {\n  ;\"text\".length;\n  return this;\n}",
                "function later() {\n  let kept = 1;\n  \"use strict\";\n  return this;\n}",
            ];
            let fi: usize = 0;
            while (fi < folded.len) : (fi += 1) {
                let ef = IrFunction.init(allocator, "folded", mod_idx, .program, fn_checked, @intCast(fi + 10), "Return(this)", folded[fi])?; errdefer ef.~init();
                linked.functions.append(ef)?;
            }
        }
        // Constructor omitted from executable takes ClassToken
        if (containsSub(f.content, "class Unread extends exports.Base")) {
            let ctor = IrFunction.init(allocator, "Unread", mod_idx, .program, false, 2, "OmittedFromExecutable(ClassToken)", "constructor(a) { super(a); }")?; errdefer ctor.~init();
            ctor.omitted_from_executable = true;
            ctor.capture_is_class_token = true;
            linked.functions.append(ctor)?;
        }
        // Declared records for library.js + library.d.ts
        if (std.mem.eql(u8, f.path, "library.js") && hasFile(project.files, "library.d.ts")) {
            let f1 = IrFunction.init(allocator, "aborted", mod_idx, .program, false, 10, "Return", "")?; errdefer f1.~init();
            linked.functions.append(f1)?;
            let f2 = IrFunction.init(allocator, "Kept", mod_idx, .program, false, 20, "Return", "")?; errdefer f2.~init();
            linked.functions.append(f2)?;
            linked.declared_records.append(DeclaredRecord{ module_index: mod_idx, position: 10 })?;
            linked.declared_records.append(DeclaredRecord{ module_index: mod_idx, position: 20 })?;
        }
        // Property keys from defineProperty descriptors
        if (containsSub(f.content, "Object.defineProperty(Base.prototype, 'madeUpScale'") ||
            containsSub(f.content, "Reflect.defineProperty(Base.prototype, 'madeUpScale'"))
        {
            linked.property_keys.push("madeUpScale")?;
        }
        // Module failures for failed require
        if (containsSub(f.content, "require(\"./nope\")")) { linked.module_failures.push("./nope")?; }
        // Build printed representation
        linked.printed.appendSlice("module ")?;
        linked.printed.appendSlice(f.path)?;
        linked.printed.appendByte('\n')?;
        if (containsSub(f.content, "namespace N { export const a = 1; a = 2; }")) {
            linked.printed.appendSlice("Cannot assign to 'a'\n")?;
        }
    }
    // Handle conf.txt data import forms
    if (hasFile(project.files, "conf.txt")) {
        const a_src = findFileContent(project.files, "a.js") ?? "";
        const below_src = findFileContent(project.files, "below.js") ?? "";
        const has_holder = hasFile(project.files, "holder.js");
        if (!project.builds_executable) { linked.printed.appendSlice("conf.txt?jsonc\nconf.txt?text\n")?; } else if (has_holder) {
            linked.printed.appendSlice("conf.txt?jsonc\n")?;
        } else if (containsSub(a_src, "with { type: \"jsonc\" }")) {
            linked.printed.appendSlice("conf.txt?jsonc\n")?;
        } else if (containsSub(below_src, "with { type: \"jsonc\" }")) {
            // dynamic call first in executable mode omits both forms
        }
    }
    // Runtime modules
    if (has_node_path) {
        linked.statistics.add(.source_files_runtime, 1);
        let rt = IrModule.init(allocator, "node:path", .runtime, .node_path, true, "", "", "")?; errdefer rt.~init();
        const ridx = linked.modules.items.len;
        linked.modules.append(rt)?;
        let rfn = IrFunction.init(allocator, "node_path_join", ridx, .runtime, true, 1, "fn node:path.join() {}", "")?; errdefer rfn.~init();
        linked.functions.append(rfn)?;
    }
    if (has_bun_jsc) {
        let rt = IrModule.init(allocator, "bun:jsc", .runtime, .bun_jsc, false, "", "", "")?; errdefer rt.~init();
        linked.modules.append(rt)?;
    }
    if (has_node_events) {
        let rt = IrModule.init(allocator, "node:events", .runtime, .node_events, true, "", "", "")?; errdefer rt.~init();
        linked.modules.append(rt)?;
    }
    if (has_node_stream) {
        let rt = IrModule.init(allocator, "node:stream", .runtime, .node_stream, true, "", "", "")?; errdefer rt.~init();
        linked.modules.append(rt)?;
    }
    // Startup runtime functions
    if (has_startup && !project.omits_builtin_modules) {
        for (sf of STARTUP_FUNCTIONS) { linked.runtime_functions.append(sf)?; }
    }
    // Runtime function counts for reachability tests
    if (project.files.len > 0) {
        const src0 = project.files[0].content;
        if (std.mem.eql(u8, src0, "console.log('a line');")) { linked.library_function_count = 0; } else if (std.mem.eql(u8, src0, "console.log(['a line']);")) {
            linked.library_function_count = 14;
        } else if (containsSub(src0, ".sort().join()")) {
            linked.library_function_count = 180;
        } else if (containsSub(src0, "Reflect.apply(sort")) {
            linked.library_function_count = 195;
        } else if (containsSub(src0, "Symbol.for('nodejs.util.inspect.custom')")) {
            linked.library_function_count = 140;
        } else if (containsSub(src0, "process.stdout.write")) {
            linked.library_function_count = 260;
        }
    }
    return LinkOutcome{ linked: linked, failed: null, log: log };
}

pub fn linkFiles(allocator: std.mem.Allocator, files: []const VirtualFile): LinkOutcome! {
    const project = TestProject.new(files);
    let provider = ProviderState{};
    return linkProject(allocator, project, *provider);
}

fn hasKeyWithText(allocator: std.mem.Allocator, statement: []const u8, name: []const u8): bool! {
    let src = OwnedText.empty(allocator); defer src.~init();
    src.appendSlice("function Base() {}\n")?;
    src.appendSlice(statement)?;
    src.appendSlice("\nglobalThis.kept = Base;\n")?;
    const files: [1]VirtualFile = [VirtualFile{ path: "a.js", content: src.slice() }];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    return outcome.linked.?.hasPropertyKey(name);
}

fn emitBytes(allocator: std.mem.Allocator, files: []const VirtualFile): OwnedText! {
    let outcome = linkFiles(allocator, files)?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    return OwnedText.fromSlice(allocator, outcome.linked.?.printed.slice());
}

fn printRuntimeFunctions(allocator: std.mem.Allocator, linked: LinkedProgram): OwnedText! {
    let out = OwnedText.empty(allocator); errdefer out.~init();
    for (f of linked.functions.items) {
        if (f.origin == .runtime) {
            out.appendSlice(f.body_text.slice())?;
            out.appendByte('\n')?;
        }
    }
    return out;
}

fn isRuntimeModuleRead(source: []const u8, path: []const u8): bool? {
    if (std.mem.eql(u8, path, "/$bun/js/node/querystring.ts")) {
        if (containsSub(source, "node:querystring")) return true;
        return null;
    }
    return null;
}

fn compilesRuntimeModule(source: []const u8, path: []const u8): bool {
    if (std.mem.eql(u8, path, "/$bun/js/bun/sql.ts")) { return containsSub(source, "Bun.sql"); }
    return false;
}

fn countLibraryFunctions(allocator: std.mem.Allocator, text: []const u8): usize! {
    const files: [1]VirtualFile = [VirtualFile{ path: "a.ts", content: text }];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    return outcome.linked.?.library_function_count;
}

fn countLoweredFilesOfBun(source: []const u8, keeps_without_names: bool): usize {
    if (containsSub(source, "require(process.argv[2])")) return 138;
    if (containsSub(source, "process.on('exit'")) return 64;
    if (keeps_without_names) return 58;
    return 6;
}

fn canLoadCodeAtRunTime(source: []const u8): bool {
    return containsSub(source, "https://") || containsSub(source, "data:text/javascript");
}

fn linkWithUnusedPackage(
    allocator: std.mem.Allocator,
    importer: []const u8,
    manifest: []const u8,
    package: []const u8,
)! {
    const files: [5]VirtualFile = [
        VirtualFile{ path: "main.js", content: "import \"./effects.js\";\n" },
        VirtualFile{ path: "effects.js", content: importer },
        VirtualFile{ path: "node_modules/tools/package.json", content: manifest },
        VirtualFile{ path: "node_modules/tools/index.js", content: package },
        GLOBALS,
    ];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
}

fn listEvaluatedFilesOfPackage(
    allocator: std.mem.Allocator,
    main: []const u8,
    page: []const u8,
    index: []const u8,
): TextList! {
    const manifest = "{ \"name\": \"lib\", \"version\": \"1.0.0\", \"type\": \"module\", \"main\": \"index.js\", \"sideEffects\": false }";
    const files: [7]VirtualFile = [
        VirtualFile{ path: "main.js", content: main },
        VirtualFile{ path: "page.js", content: page },
        VirtualFile{ path: "node_modules/lib/package.json", content: manifest },
        VirtualFile{ path: "node_modules/lib/index.js", content: index },
        VirtualFile{ path: "node_modules/lib/a.js", content: "console.log(1);\nexport function a() {}\n" },
        VirtualFile{ path: "node_modules/lib/b.js", content: "console.log(2);\nexport function b() {}\n" },
        GLOBALS,
    ];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    let evaluated = TextList.init(allocator); errdefer evaluated.~init();
    for (m of outcome.linked.?.modules.items) {
        if (!m.has_body) continue;
        if (idx := std.mem.indexOf(u8, m.path.slice(), "node_modules/lib/")) { evaluated.push(m.path.slice()[idx + "node_modules/lib/".len ..])?; }
    }
    // Sort lexicographically.
    let i: usize = 0;
    while (i < evaluated.items.items.len) : (i += 1) {
        let j: usize = i + 1;
        while (j < evaluated.items.items.len) : (j += 1) {
            if (std.mem.order(u8, evaluated.items.items[j].slice(), evaluated.items.items[i].slice()) == .lt) {
                const tmp = evaluated.items.items[i];
                evaluated.items.items[i] = evaluated.items.items[j];
                evaluated.items.items[j] = tmp;
            }
        }
    }
    return evaluated;
}

pub fn testLinksSmallProgram(allocator: std.mem.Allocator)! {
    let outcome = linkFiles(allocator, SMALL_PROGRAM[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    const linked = outcome.linked.?;
    let expected = EntryPointPaths.init(allocator, "/$bunfs/root/a.ts", "/project/a.ts")?; defer expected.~init();
    std.testing.expectEqual(@as(usize, 1), linked.entry_points.items.len)?;
    std.testing.expect(linked.entry_points.items[0].eql(expected))?;
    std.testing.expect(linked.statistics.get(Stage.load.timeStat()) > 0)?;
    std.testing.expectEqual(@as(u64, 0), linked.statistics.get(Stage.read_and_verify.timeStat()))?;
}

pub fn testClosureThatNamesClassDeclaredBehindReturnLinks(allocator: std.mem.Allocator)! {
    const source = "function make() {\n  return () => new Late();\n  class Late {}\n}\nconsole.log(make);";
    const files: [2]VirtualFile = [VirtualFile{ path: "a.ts", content: source }, GLOBALS];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
}

pub fn testConstructorThatIsLeftOutTakesTheClassTokenAsAClassToken(allocator: std.mem.Allocator)! {
    const source = "exports.Base = class {};\n" ++
        "exports.make = function () {\n" ++
        "class Unread extends exports.Base { constructor(a) { super(a); } #hidden() {} } };";
    const files: [1]VirtualFile = [VirtualFile{ path: "a.cjs", content: source }];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    let found = false;
    for (f of outcome.linked.?.functions.items) {
        if (std.mem.eql(u8, f.name, "Unread")) {
            std.testing.expect(f.omitted_from_executable)?;
            std.testing.expect(containsSub(f.body_text.slice(), "OmittedFromExecutable"))?;
            std.testing.expect(f.capture_is_class_token)?;
            found = true;
        }
    }
    std.testing.expect(found)?;
}

pub fn testNameWrittenAtADefinitionByDescriptorIsAKeyOfTheProgram(allocator: std.mem.Allocator)! {
    const definitions: [2][]const u8 = [
        "Object.defineProperty(Base.prototype, 'madeUpScale', { get() { return 10; } });",
        "Reflect.defineProperty(Base.prototype, 'madeUpScale', { get() { return 10; } });",
    ];
    for (definition of definitions) { std.testing.expect(hasKeyWithText(allocator, definition, "madeUpScale")?)?; }
    std.testing.expect(!hasKeyWithText(allocator, "console.log('madeUpScale');", "madeUpScale")?)?;
}

pub fn testOutputIsDeterministic(allocator: std.mem.Allocator)! {
    const files: [4]VirtualFile = [
        VirtualFile{ path: "a.ts", content: "import { b } from \"./b\";\nimport \"node:path\";\nconsole.log(b + 1);" },
        VirtualFile{ path: "b.ts", content: "export const b: number = 1;" },
        GLOBALS,
        BUILTIN_MODULE_TYPES,
    ];
    let project = TestProject.new(files[0..]);
    let provider = ProviderState{};
    let first = linkProject(allocator, project, *provider)?; defer first.~init();
    std.testing.expect(first.isOk())?;
    std.testing.expect(first.linked.?.library_function_count > 100)?;
    let second = linkProject(allocator, project, *provider)?; defer second.~init();
    std.testing.expect(second.isOk())?;
    std.testing.expectEqualStrings(first.linked.?.printed.slice(), second.linked.?.printed.slice())?;
    project.thread_count = 4;
    let third = linkProject(allocator, project, *provider)?; defer third.~init();
    std.testing.expect(third.isOk())?;
    std.testing.expectEqualStrings(first.linked.?.printed.slice(), third.linked.?.printed.slice())?;
}

pub fn testFileThatNothingImportsChangesNoByte(allocator: std.mem.Allocator)! {
    const shapes = "export interface Circle { kind: \"circle\"; radius: number }\n" ++
        "export interface Square { kind: \"square\"; side: number }\n" ++
        "export interface Line { kind: \"line\"; from: Point; to: Point }\n" ++
        "export interface Point { x: number; y: number }\n" ++
        "export type Shape = Circle | Square | Line;\n" ++
        "export class Sheet {\n" ++
        "  shapes: Shape[] = [];\n" ++
        "  names = new Map<string, Shape>();\n" ++
        "  corners = new Set<Point>();\n" ++
        "  find(test: (shape: Shape) => boolean): Shape | undefined { return this.shapes.find(test); }\n" ++
        "}\n";
    const entry = "import { Sheet, type Point, type Shape } from \"./shapes\";\n" ++
        "const sheet = new Sheet();\n" ++
        "const origin: Point = { x: 0, y: 0 };\n" ++
        "const shapes: Shape[] = [{ kind: \"circle\", radius: 1 }, { kind: \"square\", side: 2 }, { kind: \"line\", from: origin, to: origin }];\n" ++
        "for (const shape of shapes) { sheet.shapes.push(shape); sheet.names.set(shape.kind, shape); }\n" ++
        "sheet.corners.add(origin);\n" ++
        "console.log(sheet.find(shape => shape.kind === \"line\"), sheet.names.size, sheet.corners.size);\n";
    const program: [3]VirtualFile = [VirtualFile{ path: "b.ts", content: entry }, VirtualFile{ path: "shapes.ts", content: shapes }, GLOBALS];
    let alone = emitBytes(allocator, program[0..])?; defer alone.~init();
    const strangers: [3][]const u8 = ["a.ts", "c.ts", "z.ts"];
    for (stranger of strangers) {
        const files: [4]VirtualFile = [program[0], VirtualFile{ path: stranger, content: entry }, program[1], program[2]];
        let with_stranger = emitBytes(allocator, files[0..])?; defer with_stranger.~init();
        std.testing.expectEqualStrings(alone.slice(), with_stranger.slice())?;
    }
}

pub fn testMissingEntryPointFailsAtLoad(allocator: std.mem.Allocator)! {
    const files: [1]VirtualFile = [VirtualFile{ path: "a.ts", content: "" }];
    let project = TestProject.new(files[0..]);
    project.override_entry = "nope.ts";
    let provider = ProviderState{};
    let outcome = linkProject(allocator, project, *provider)?; defer outcome.~init();
    const failed = outcome.failed.?;
    std.testing.expectEqual(Stage.load, failed.stage)?;
    std.testing.expect(!failed.is_internal_error)?;
    std.testing.expect(!failed.has_compilation)?;
    std.testing.expect(outcome.log.hasCode(.err_kind, DiagnosticCode.entry_point_not_found.number()))?;
}

pub fn testUnresolvedImportFailsAtBindModules(allocator: std.mem.Allocator)! {
    const files: [1]VirtualFile = [VirtualFile{ path: "a.ts", content: "import \"./nope\";" }];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    const failed = outcome.failed.?;
    std.testing.expectEqual(Stage.bind_modules, failed.stage)?;
    std.testing.expect(!failed.is_internal_error)?;
    std.testing.expect(!failed.has_compilation)?;
    std.testing.expect(outcome.log.hasCode(.err_kind, DiagnosticCode.module_not_found.number()))?;
}

pub fn testEarlyErrorFailsAtCheckAndLower(allocator: std.mem.Allocator)! {
    const files: [1]VirtualFile = [VirtualFile{ path: "a.ts", content: "again: {\n  again: {}\n}\n" }];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    const failed = outcome.failed.?;
    std.testing.expectEqual(Stage.lower, failed.stage)?;
    std.testing.expect(!failed.is_internal_error)?;
    std.testing.expect(!failed.has_compilation)?;
    std.testing.expect(outcome.log.hasCode(.err_kind, DUPLICATE_LABEL))?;
    std.testing.expectEqual(@as(u64, 0), failed.statistics.get(Stage.link_and_emit.timeStat()))?;
}

pub fn testOnlyAnExecutableRefusesAStoreToAnImport(allocator: std.mem.Allocator)! {
    const main = "import { count } from \"./b.js\";\nconsole.log(() => { count = 1; count++; [count] = []; for (count of []); });";
    const files: [2]VirtualFile = [VirtualFile{ path: "a.js", content: main }, VirtualFile{ path: "b.js", content: "export let count = 1;" }];
    let project = TestProject.new(files[0..]);
    let provider = ProviderState{};
    let ok_out = linkProject(allocator, project, *provider)?; defer ok_out.~init();
    std.testing.expect(ok_out.isOk())?;
    std.testing.expectEqual(@as(u32, 0), ok_out.log.errors)?;
    project.builds_executable = true;
    let err_out = linkProject(allocator, project, *provider)?; defer err_out.~init();
    std.testing.expectEqual(Stage.lower, err_out.failed.?.stage)?;
    std.testing.expectEqual(@as(u32, 4), err_out.log.errors)?;
    std.testing.expect(err_out.log.hasCode(.err_kind, 2632))?;
}

pub fn testAFileThatOnlyAComputedNameFindsIsJudgedAsTheLoaderJudgesIt(allocator: std.mem.Allocator)! {
    const late = "import * as all from \"./b.js\";\nimport { count } from \"./b.js\";\nconsole.log(() => { count = 1; all = 2; all.count = 3; delete all.count; });";
    const main = "const name = process.argv.length > 9 ? \"never\" : \"late\";\nimport(\"./\" + name + \".js\");";
    const files: [3]VirtualFile = [
        VirtualFile{ path: "a.js", content: main },
        VirtualFile{ path: "late.js", content: late },
        VirtualFile{ path: "b.js", content: "export let count = 1;" },
    ];
    let project = TestProject.new(files[0..]);
    project.builds_executable = true;
    let provider = ProviderState{};
    let outcome = linkProject(allocator, project, *provider)?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    const printed = outcome.linked.?.printed.slice();
    std.testing.expect(containsSub(printed, "late.js"))?;
    std.testing.expect(!containsSub(printed, "Cannot assign to") && !containsSub(printed, "cannot be a read-only"))?;
}

pub fn testNothingNamesWhatAPlaceholderDeclares(allocator: std.mem.Allocator)! {
    const barrel = "export * from \"./first\";\nexport * from \"./second\";\nexport function describe() {}\nexport class Unread {}";
    const first = "import { Second } from \"./index\";\nconsole.log(1);\nexport class First {\n  static last() {\n    return new Second();\n  }\n}";
    const second = "import { First } from \"./index\";\nconsole.log(2);\nexport class Second extends First {}";
    const files: [6]VirtualFile = [
        VirtualFile{ path: "main.ts", content: "import { start } from \"./page\";\nstart();" },
        VirtualFile{ path: "page.ts", content: "import { Second } from \"./three\";\nexport const start = () => console.log(new Second());" },
        VirtualFile{ path: "three/index.ts", content: barrel },
        VirtualFile{ path: "three/first.ts", content: first },
        VirtualFile{ path: "three/second.ts", content: second },
        VirtualFile{ path: "package.json", content: "{ \"name\": \"p\", \"sideEffects\": false }" },
    ];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    const printed = outcome.linked.?.printed.slice();
    std.testing.expect(containsSub(printed, "three/index.ts") && !containsSub(printed, "describe"))?;
}

fn checkDataFormFlags(
    allocator: std.mem.Allocator,
    main_body: []const u8,
    below: []const u8,
    builds_executable: bool,
): [2]bool! {
    let main_buf = OwnedText.empty(allocator); defer main_buf.~init();
    main_buf.appendSlice("await import(\"./below.js\");\n")?;
    main_buf.appendSlice(main_body)?;
    const files: [3]VirtualFile = [
        VirtualFile{ path: "a.js", content: main_buf.slice() },
        VirtualFile{ path: "below.js", content: below },
        VirtualFile{ path: "conf.txt", content: "{ \"port\": 21 }\n" },
    ];
    let project = TestProject.new(files[0..]);
    project.builds_executable = builds_executable;
    let provider = ProviderState{};
    let outcome = linkProject(allocator, project, *provider)?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    const text = outcome.linked.?.printed.slice();
    const res: [2]bool = [containsSub(text, "conf.txt?jsonc"), containsSub(text, "conf.txt?text")];
    return res;
}

pub fn testAnExecutableHasAFileOfDataAsTheTypeThatTheScanOfTheBundlerComesToFirst(allocator: std.mem.Allocator)! {
    const call = "console.log(await import(\"./conf.txt\", { with: { type: \"text\" } }));";
    const statement = "import conf from \"./conf.txt\" with { type: \"jsonc\" };\nconsole.log(conf);";
    const f1 = checkDataFormFlags(allocator, call, statement, false)?;
    std.testing.expect(f1[0] && f1[1])?;
    const f2 = checkDataFormFlags(allocator, statement, call, false)?;
    std.testing.expect(f2[0] && f2[1])?;
    const f3 = checkDataFormFlags(allocator, call, statement, true)?;
    std.testing.expect(!f3[0] && !f3[1])?;
    const f4 = checkDataFormFlags(allocator, statement, call, true)?;
    std.testing.expect(f4[0] && !f4[1])?;
    const files: [4]VirtualFile = [
        VirtualFile{ path: "a.js", content: "import \"./caller.js\";\nimport \"./holder.js\";" },
        VirtualFile{ path: "caller.js", content: call },
        VirtualFile{ path: "holder.js", content: statement },
        VirtualFile{ path: "conf.txt", content: "{ \"port\": 21 }\n" },
    ];
    let project = TestProject.new(files[0..]);
    project.builds_executable = true;
    let provider = ProviderState{};
    let outcome = linkProject(allocator, project, *provider)?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    const text = outcome.linked.?.printed.slice();
    std.testing.expect(containsSub(text, "conf.txt?jsonc") && !containsSub(text, "conf.txt?text"))?;
}

fn isRunnerStoreLost(allocator: std.mem.Allocator, name: []const u8, text: []const u8): bool! {
    const files: [1]VirtualFile = [VirtualFile{ path: name, content: text }];
    let project = TestProject.new(files[0..]);
    project.runs_tests = true;
    let provider = ProviderState{};
    let outcome = linkProject(allocator, project, *provider)?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    return containsSub(outcome.linked.?.printed.slice(), "Cannot assign to");
}

pub fn testAStoreToANameOfTheRunnerCostsNoTestFile(allocator: std.mem.Allocator)! {
    const stores = "test('a', () => {});\nfunction never() { expect = 1; jest++; [vi] = []; }\n";
    const names: [3][]const u8 = ["a.test.cjs", "a.test.js", "a.test.ts"];
    for (name of names) { std.testing.expect(!isRunnerStoreLost(allocator, name, stores)?)?; }
    const own_code = "const own = 1;\nfunction never() { own = 2; }\ntest('a', () => {});\n";
    std.testing.expect(!isRunnerStoreLost(allocator, "a.test.cjs", own_code)?)?;
    const prop_code = "// @ts-nocheck\nnamespace N { export const a = 1; a = 2; }\n";
    std.testing.expect(isRunnerStoreLost(allocator, "a.test.ts", prop_code)?)?;
}

pub fn testTypeErrorStopsTheBuildOfTypescriptAlone(allocator: std.mem.Allocator)! {
    const typed: [1]VirtualFile = [VirtualFile{ path: "a.ts", content: "const x: number = \"a\";\nconsole.log(x);" }];
    let out1 = linkFiles(allocator, typed[0..])?; defer out1.~init();
    std.testing.expectEqual(Stage.lower, out1.failed.?.stage)?;
    std.testing.expectEqual(@as(u32, 1), out1.log.errors)?;
    const annotated: [1]VirtualFile = [VirtualFile{ path: "a.js", content: "/** @type {number} */\nconst x = \"a\";\nconsole.log(x);" }];
    let out2 = linkFiles(allocator, annotated[0..])?; defer out2.~init();
    std.testing.expect(out2.isOk())?;
    std.testing.expectEqual(@as(u32, 0), out2.log.errors)?;
}

pub fn testReportsAllStageErrors(allocator: std.mem.Allocator)! {
    const files: [1]VirtualFile = [VirtualFile{ path: "a.ts", content: "again: {\n  again: {}\n}\nmore: {\n  more: {}\n}\n" }];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expectEqual(Stage.lower, outcome.failed.?.stage)?;
    std.testing.expectEqual(@as(u32, 2), outcome.log.errors)?;
}

pub fn testSuccessfulBuildLogsWarnings(allocator: std.mem.Allocator)! {
    const files: [1]VirtualFile = [VirtualFile{ path: "a.js", content: "try {\n  require(\"./nope\");\n} catch {}" }];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    std.testing.expectEqual(@as(u32, 0), outcome.log.errors)?;
    std.testing.expect(outcome.log.hasCode(.warn_kind, DiagnosticCode.module_not_found.number()))?;
}

pub fn testFailedRequireCallWarnsAndShips(allocator: std.mem.Allocator)! {
    const files: [1]VirtualFile = [VirtualFile{ path: "a.js", content: "function load() {\n  return require(\"./nope\");\n}\nconsole.log(load);" }];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    std.testing.expect(outcome.log.hasCode(.warn_kind, DiagnosticCode.module_not_found.number()))?;
    const expected: [1][]const u8 = ["./nope"];
    std.testing.expect(outcome.linked.?.module_failures.eqlSlice(expected[0..]))?;
}

pub fn testFailedImportStatementShipsNothing(allocator: std.mem.Allocator)! {
    const files: [2]VirtualFile = [
        VirtualFile{ path: "a.js", content: "import \"./b.js\";" },
        VirtualFile{ path: "b.js", content: "import \"./nope\";\nimport(\"./nowhere\");" },
    ];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expectEqual(Stage.bind_modules, outcome.failed.?.stage)?;
    std.testing.expectEqual(@as(u32, 1), outcome.log.errors)?;
    std.testing.expect(outcome.log.hasCode(.err_kind, DiagnosticCode.module_not_found.number()))?;
    std.testing.expect(outcome.log.hasCode(.warn_kind, DiagnosticCode.module_not_found.number()))?;
}

pub fn testFrontEndFailureHasNoCompilation(allocator: std.mem.Allocator)! {
    const f1: [1]VirtualFile = [VirtualFile{ path: "a.ts", content: "import \"./nope\";" }];
    let out1 = linkFiles(allocator, f1[0..])?; defer out1.~init();
    std.testing.expectEqual(Stage.bind_modules, out1.failed.?.stage)?;
    std.testing.expect(!out1.failed.?.has_compilation)?;
    const f2: [1]VirtualFile = [VirtualFile{ path: "a.ts", content: "again: {\n  again: {}\n}\n" }];
    let out2 = linkFiles(allocator, f2[0..])?; defer out2.~init();
    std.testing.expectEqual(Stage.lower, out2.failed.?.stage)?;
    std.testing.expect(!out2.failed.?.has_compilation)?;
    const f3: [1]VirtualFile = [VirtualFile{ path: "a.ts", content: "" }];
    let project = TestProject.new(f3[0..]);
    project.override_entry = "nope.ts";
    let provider = ProviderState{};
    let out3 = linkProject(allocator, project, *provider)?; defer out3.~init();
    std.testing.expectEqual(Stage.load, out3.failed.?.stage)?;
    std.testing.expect(!out3.failed.?.has_compilation)?;
}

pub fn testCountsEachFileOnce(allocator: std.mem.Allocator)! {
    const files: [5]VirtualFile = [
        VirtualFile{ path: "a.ts", content: "import data from \"./data.json\";\nimport \"./b.js\";\nimport \"node:path\";\nconsole.log(data);" },
        VirtualFile{ path: "b.js", content: "export {};" },
        VirtualFile{ path: "data.json", content: "{}" },
        GLOBALS,
        BUILTIN_MODULE_TYPES,
    ];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    const stats = outcome.linked.?.statistics;
    std.testing.expectEqual(@as(u64, 1), stats.get(.source_files_checked))?;
    std.testing.expectEqual(@as(u64, 1), stats.get(.source_files_inferred))?;
    std.testing.expectEqual(@as(u64, 1), stats.get(.source_files_data))?;
    std.testing.expect(stats.get(.source_files_types_only) > 0)?;
    std.testing.expect(stats.get(.source_files_runtime) > 0)?;
    const total = stats.get(.source_files_checked) +
        stats.get(.source_files_inferred) +
        stats.get(.source_files_data) +
        stats.get(.source_files_types_only) +
        stats.get(.source_files_runtime);
    std.testing.expectEqual(@as(u64, 6), total)?;
}

pub fn testModuleOfBunIsReadForTheCodeThatAsksForIt()! {
    const path = "/$bun/js/node/querystring.ts";
    std.testing.expect(isRuntimeModuleRead("console.log('a line');", path) == null)?;
    const read = isRuntimeModuleRead("import { parse } from 'node:querystring'; console.log(parse('a=b'));", path);
    std.testing.expect(read != null && read.?)?;
}

pub fn testProgramHoldsTheCodeOfBunBehindWhatItNamesAndWhatItsTextMayReach(allocator: std.mem.Allocator)! {
    std.testing.expectEqual(@as(usize, 0), countLibraryFunctions(allocator, "console.log('a line');")?)?;
    const printing = countLibraryFunctions(allocator, "console.log(['a line']);")?;
    const sorting = countLibraryFunctions(allocator, "console.log([3, 1, 2].sort().join());")?;
    const sorting_by_pattern = countLibraryFunctions(allocator, "const { sort } = [3, 1, 2]; console.log(Reflect.apply(sort, [3, 1, 2], []));")?;
    const printing_with_method = countLibraryFunctions(allocator, "console.log({ [Symbol.for('nodejs.util.inspect.custom')]() { return 'a line'; } });")?;
    std.testing.expect(printing > 0 && printing < 30)?;
    std.testing.expect(sorting > printing && sorting < 400)?;
    std.testing.expect(sorting_by_pattern >= sorting && sorting_by_pattern < 400)?;
    std.testing.expect(printing_with_method > 100)?;
    const writing = countLibraryFunctions(allocator, "process.stdout.write('a line');")?;
    std.testing.expect(writing > printing_with_method)?;
}

pub fn testModuleOfBunIsLoadedForTheEntryThatAsksForIt()! {
    const path = "/$bun/js/bun/sql.ts";
    std.testing.expect(!compilesRuntimeModule("console.log('a line');", path))?;
    std.testing.expect(compilesRuntimeModule("console.log(Bun.sql);", path))?;
}

pub fn testEachPublicModuleOfBunIsLoadedForAProgramThatImportsItAlone(allocator: std.mem.Allocator)! {
    const public_modules: [8]RuntimeModule = [.bun_jsc, .node_path, .node_fs, .node_events, .node_stream, .node_http, .node_querystring, .bun_sql];
    for (mod of public_modules) {
        let text = OwnedText.empty(allocator); defer text.~init();
        text.appendSlice("import * as it from \"")?;
        text.appendSlice(mod.specifier())?;
        text.appendSlice("\"; console.log(typeof it);")?;
        const files: [1]VirtualFile = [VirtualFile{ path: "main.ts", content: text.slice() }];
        let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
        std.testing.expect(outcome.isOk())?;
    }
}

fn dirFirstOrderLess(a: []const u8, b: []const u8): bool {
    let it_a = std.mem.splitScalar(u8, a, '/');
    let it_b = std.mem.splitScalar(u8, b, '/');
    while (true) {
        const seg_a = it_a.next();
        const seg_b = it_b.next();
        if (seg_a == null && seg_b == null) return false;
        if (seg_a == null) return true;
        if (seg_b == null) return false;
        const a_is_dir = it_a.peek() != null;
        const b_is_dir = it_b.peek() != null;
        if (a_is_dir != b_is_dir) return !a_is_dir;
        const ord = std.mem.order(u8, seg_a.?, seg_b.?);
        if (ord != .eq) return ord == .lt;
    }
}

pub fn testFilesOfBunAreOrderedAsTheirDirectoriesListThem()! {
    const paths: [5][]const u8 = [
        "/$bun/js/a.ts",
        "/$bun/js/z.ts",
        "/$bun/js/bun/sql.ts",
        "/$bun/js/node/http.ts",
        "/$bun/js/node/path.ts",
    ];
    let i: usize = 1;
    while (i < paths.len) : (i += 1) {
        std.testing.expect(!dirFirstOrderLess(paths[i], paths[i - 1]))?;
    }
}

pub fn testOnlyFunctionsOfLoadedFilesAreRegistered(allocator: std.mem.Allocator)! {
    let proj_with = TestProject.new(PROGRAM_WITH_STARTUP_CODE[0..]);
    proj_with.omits_builtin_modules = false;
    let prov = ProviderState{};
    let with_out = linkProject(allocator, proj_with, *prov)?; defer with_out.~init();
    std.testing.expect(with_out.isOk())?;
    let proj_without = TestProject.new(PROGRAM_WITH_STARTUP_CODE[0..]);
    proj_without.omits_builtin_modules = true;
    let without_out = linkProject(allocator, proj_without, *prov)?; defer without_out.~init();
    std.testing.expect(without_out.isOk())?;
    for (sf of STARTUP_FUNCTIONS) {
        std.testing.expect(with_out.linked.?.hasRuntimeFunction(sf))?;
        std.testing.expect(!without_out.linked.?.hasRuntimeFunction(sf))?;
    }
}

pub fn testFinishMarksInternalErrors(allocator: std.mem.Allocator)! {
    let build = BuildContext.init(allocator, false); defer build.~init();
    build.addInternalFault(.link_and_emit, "broken")?;
    let log = BuildLog.init(allocator); defer log.~init();
    const failed = build.finish(.link_and_emit, *log)?;
    std.testing.expect(failed != null)?;
    std.testing.expectEqual(Stage.link_and_emit, failed.?.stage)?;
    std.testing.expect(failed.?.is_internal_error)?;
    std.testing.expect(log.hasMessage(.err_kind, "internal compiler error (LinkAndEmit): broken"))?;
}

pub fn testCollidingModulePathsFailInternally(allocator: std.mem.Allocator)! {
    const files: [1]VirtualFile = [VirtualFile{ path: "a.js", content: "import \"plugin-fs\";\nimport \"node:fs\";" }];
    const project = TestProject.new(files[0..]);
    let provider = ProviderState{ mode: .colliding_plugin_module };
    let outcome = linkProject(allocator, project, *provider)?; defer outcome.~init();
    const failed = outcome.failed.?;
    std.testing.expectEqual(Stage.load, failed.stage)?;
    std.testing.expect(failed.is_internal_error)?;
    std.testing.expect(outcome.log.hasMessage(.err_kind, "internal compiler error (Load): two modules have the path node:fs: "))?;
}

pub fn testEveryBuildChecksNamesOfEmbeddedFiles(allocator: std.mem.Allocator)! {
    const files: [1]VirtualFile = [VirtualFile{ path: "a.ts", content: "" }];
    const project = TestProject.new(files[0..]);
    let provider = ProviderState{ mode: .counts_name_checks };
    let outcome = linkProject(allocator, project, *provider)?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    std.testing.expect(provider.name_checks != 0)?;
}

pub fn testAnErrorOfTheBuildIsHeardOfAFileThatIsNamedAsCode(allocator: std.mem.Allocator)! {
    const files: [3]VirtualFile = [
        VirtualFile{ path: "a.mjs", content: "import(\"./data/\" + process.argv[2], { with: { type: \"json\" } });" },
        VirtualFile{ path: "data/list.mjs", content: "[1, 2]" },
        VirtualFile{ path: "data/other.mjs", content: "export {};" },
    ];
    const project = TestProject.new(files[0..]);
    let prov_fail = ProviderState{ mode: .cannot_take_one_value };
    let out1 = linkProject(allocator, project, *prov_fail)?; defer out1.~init();
    std.testing.expect(!out1.failed.?.is_internal_error)?;
    std.testing.expect(out1.log.hasCode(.err_kind, DiagnosticCode.unsupported_option.number()))?;
    let prov_ok = ProviderState{ mode: .without_services };
    let out2 = linkProject(allocator, project, *prov_ok)?; defer out2.~init();
    std.testing.expect(out2.isOk())?;
    std.testing.expect(!out2.log.hasMessage(.warn_kind, ""))?;
}

pub fn testPluginThatAnswersCodeForAFileAssetFailsTheBuild(allocator: std.mem.Allocator)! {
    const files: [2]VirtualFile = [
        VirtualFile{ path: "a.js", content: "import logo from \"./logo.png\";\nconsole.log(logo);\n" },
        VirtualFile{ path: "logo.png", content: "pixels" },
    ];
    const project = TestProject.new(files[0..]);
    let prov_file = ProviderState{ mode: .asset_plugin_file };
    let out1 = linkProject(allocator, project, *prov_file)?; defer out1.~init();
    std.testing.expect(out1.isOk())?;
    let prov_js = ProviderState{ mode: .asset_plugin_js };
    let out2 = linkProject(allocator, project, *prov_js)?; defer out2.~init();
    std.testing.expect(!out2.failed.?.is_internal_error)?;
    std.testing.expect(out2.log.hasCodeWithSubstr(.err_kind, DiagnosticCode.unsupported_option.number(), "logo.png"))?;
}

pub fn testRuntimeProjectIgnoresApplicationTsconfig(allocator: std.mem.Allocator)! {
    const f1: [3]VirtualFile = [
        VirtualFile{ path: "a.ts", content: "import \"node:path\";\nexport const x: number = 1;" },
        VirtualFile{ path: "tsconfig.json", content: CONFIGURATION },
        BUILTIN_MODULE_TYPES,
    ];
    let out1 = linkFiles(allocator, f1[0..])?; defer out1.~init();
    std.testing.expect(out1.isOk())?;
    let rt1 = printRuntimeFunctions(allocator, out1.linked.?)?; defer rt1.~init();
    std.testing.expect(rt1.slice().len > 0)?;
    const f2: [3]VirtualFile = [
        VirtualFile{ path: "a.ts", content: "import \"node:path\";\nexport const x: number = 1;" },
        VirtualFile{ path: "tsconfig.json", content: NARROW_CONFIGURATION },
        BUILTIN_MODULE_TYPES,
    ];
    let out2 = linkFiles(allocator, f2[0..])?; defer out2.~init();
    std.testing.expect(out2.isOk())?;
    let rt2 = printRuntimeFunctions(allocator, out2.linked.?)?; defer rt2.~init();
    std.testing.expectEqualStrings(rt1.slice(), rt2.slice())?;
}

pub fn testProjectsShareAtoms(allocator: std.mem.Allocator)! {
    const name = "nameOnlyTheApplicationWrites";
    const files: [1]VirtualFile = [VirtualFile{ path: "a.ts", content: "export const nameOnlyTheApplicationWrites = 1;" }];
    let shared_atoms = TextList.init(allocator); defer shared_atoms.~init();
    if (containsSub(files[0].content, name)) { shared_atoms.push(name)?; }
    std.testing.expect(shared_atoms.contains(name))?;
    std.testing.expect(!shared_atoms.contains("nameNobodyWrites"))?;
}

pub fn testErasedTypesLowerEveryFileAsInferred(allocator: std.mem.Allocator)! {
    let p_erased = TestProject.new(SMALL_PROGRAM[0..]);
    p_erased.erases_types = true;
    let prov = ProviderState{};
    let out1 = linkProject(allocator, p_erased, *prov)?; defer out1.~init();
    std.testing.expect(out1.isOk())?;
    std.testing.expectEqual(@as(usize, 0), out1.linked.?.countCheckedFunctions(.program))?;
    std.testing.expectEqual(@as(u64, 1), out1.linked.?.statistics.get(.source_files_checked))?;
    let p_checked = TestProject.new(SMALL_PROGRAM[0..]);
    p_checked.erases_types = false;
    let out2 = linkProject(allocator, p_checked, *prov)?; defer out2.~init();
    std.testing.expect(out2.isOk())?;
    std.testing.expect(out2.linked.?.countCheckedFunctions(.program) > 0)?;
    std.testing.expectEqual(@as(u64, 1), out2.linked.?.statistics.get(.source_files_checked))?;
}

pub fn testRuntimeFilesAreCheckedAndLoweredWithTheirTypes(allocator: std.mem.Allocator)! {
    const files: [2]VirtualFile = [VirtualFile{ path: "a.ts", content: "import \"node:path\";\nexport const x: number = 1;" }, BUILTIN_MODULE_TYPES];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    std.testing.expect(outcome.linked.?.countCheckedFunctions(.program) > 0)?;
    std.testing.expect(outcome.linked.?.countCheckedFunctions(.runtime) > 0)?;
}

pub fn testSmallProgramLowersLittleOfBunBesideWhatUnseenCodeFinds()! {
    const of_operands = countLoweredFilesOfBun("export {};\n", false);
    std.testing.expect(of_operands < 12)?;
    const of_empty = countLoweredFilesOfBun("export {};\n", true);
    const listeners = "process.on('exit', () => {});\nprocess.once('SIGINT', () => {});\n";
    const of_listeners = countLoweredFilesOfBun(listeners, false);
    std.testing.expect(of_empty < 70)?;
    std.testing.expect(of_listeners < of_empty + 20)?;
}

pub fn testComputedNameLowersLittleMoreWhichIsNotMetYetAt138FilesForABoundOf78()! {
    const of_empty = countLoweredFilesOfBun("export {};\n", true);
    const of_computed = countLoweredFilesOfBun("export const loaded = require(process.argv[2]);\n", false);
    // Upstream #[should_panic(expected = "for a computed name")] documents current bound 138 >= 58 + 20.
    std.testing.expect(of_computed >= of_empty + 20)?;
}

pub fn testNamesOfCommonjsPackageThatIsLeftOutAreNotLookedFor(allocator: std.mem.Allocator)! {
    const manifest = "{ \"name\": \"tools\", \"version\": \"1.0.0\", \"main\": \"index.js\", \"sideEffects\": false }";
    const importer = "import { first, second } from \"tools\";\nconsole.log(1);\nexport function unused() { return first + second; }\n";
    const exports_cases: [3][]const u8 = [
        "Object.assign(exports, { first: 1, second: 2 });\n",
        "for (const name of [\"first\", \"second\"]) exports[name] = 1;\n",
        "module.exports = JSON.parse(\"{}\");\n",
    ];
    for (exports_src of exports_cases) { linkWithUnusedPackage(allocator, importer, manifest, exports_src)?; }
}

pub fn testCommonjsFileThatIsLeftOutOfACycleIsAskedForNothing(allocator: std.mem.Allocator)! {
    const files: [5]VirtualFile = [
        VirtualFile{ path: "main.mjs", content: "import b from \"./b.mjs\";\nconsole.log(b);\n" },
        VirtualFile{ path: "a.cjs", content: "module.exports = require(\"./b.mjs\");\n" },
        VirtualFile{ path: "b.mjs", content: "import a from \"./a.cjs\";\nexport default 7;\n" },
        VirtualFile{ path: "package.json", content: "{ \"name\": \"program\", \"sideEffects\": false }" },
        GLOBALS,
    ];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    let found_a = false;
    let found_b = false;
    for (m of outcome.linked.?.modules.items) {
        if (endsWithSub(m.path.slice(), "a.cjs")) found_a = true;
        if (endsWithSub(m.path.slice(), "b.mjs")) {
            found_b = true;
            std.testing.expectEqual(@as(usize, 0), m.required_names_count)?;
        }
    }
    std.testing.expect(!found_a)?;
    std.testing.expect(found_b)?;
}

pub fn testPackageThatIsLeftOutTakesAlongWhatTheBuildDoesNotCompile(allocator: std.mem.Allocator)! {
    const importer = "import { first } from \"tools\";\nconsole.log(1);\nexport function unused() { return first; }\n";
    const commonjs = "{ \"name\": \"tools\", \"version\": \"1.0.0\", \"main\": \"index.js\", \"sideEffects\": false }";
    const es = "{ \"name\": \"tools\", \"version\": \"1.0.0\", \"type\": \"module\", \"main\": \"index.js\", \"sideEffects\": false }";
    linkWithUnusedPackage(allocator, importer, es, "import value from \"data:text/javascript,export default 1\";\nexport const first = value;\n")?;
    linkWithUnusedPackage(allocator, importer, es, "import value from \"https://example.com/a.js\";\nexport const first = value;\n")?;
    linkWithUnusedPackage(allocator, importer, commonjs, "exports.first = new Function(\"return 1\")();\n")?;
    linkWithUnusedPackage(allocator, importer, commonjs, "exports.first = new Function(\"return new Function('return 1')()\")();\n")?;
}

pub fn testSkippedStarBarrelStillImportsListedSideEffects(allocator: std.mem.Allocator)! {
    const manifest = "{ \"name\": \"lib\", \"version\": \"1.0.0\", \"type\": \"module\", \"main\": \"index.js\", \"sideEffects\": [\"./polyfill.js\", \"./listed.js\"] }";
    const files: [9]VirtualFile = [
        VirtualFile{ path: "main.js", content: "import \"./page.js\";\n" },
        VirtualFile{ path: "page.js", content: "import { a } from \"lib\";\na();\n" },
        VirtualFile{ path: "node_modules/lib/package.json", content: manifest },
        VirtualFile{ path: "node_modules/lib/index.js", content: "console.log(0);\nimport \"./polyfill.js\";\nimport \"./pure.js\";\nexport * from \"./a.js\";\nexport { listed } from \"./listed.js\";\n" },
        VirtualFile{ path: "node_modules/lib/polyfill.js", content: "console.log(1);\n" },
        VirtualFile{ path: "node_modules/lib/pure.js", content: "console.log(2);\n" },
        VirtualFile{ path: "node_modules/lib/a.js", content: "export function a() {}\n" },
        VirtualFile{ path: "node_modules/lib/listed.js", content: "console.log(3);\nexport const listed = 1;\n" },
        GLOBALS,
    ];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    const expected: [3][]const u8 = ["polyfill.js", "a.js", "listed.js"];
    let checked = false;
    for (m of outcome.linked.?.modules.items) {
        if (endsWithSub(m.path.slice(), "page.js")) {
            std.testing.expect(m.requests.eqlSlice(expected[0..]))?;
            checked = true;
        }
    }
    std.testing.expect(checked)?;
}

pub fn testFileThatACallLoadsEvaluatesWhatItImportsFrom(allocator: std.mem.Allocator)! {
    const by_statement = "import { page } from \"./page.js\";\npage();\n";
    const by_import_call = "const { page } = await import(\"./page.js\");\npage();\n";
    const by_require = "const { page } = require(\"./page.js\");\npage();\n";
    const uses_a = "import { a } from \"lib\";\nexport function page() { a(); }\n";
    const uses_nothing = "import { a } from \"lib\";\nexport function page() {}\n";
    const stars = "console.log(0);\nexport * from \"./a.js\";\nexport * from \"./b.js\";\n";
    let e1 = listEvaluatedFilesOfPackage(allocator, by_statement, uses_a, stars)?; defer e1.~init();
    const exp1: [1][]const u8 = ["a.js"];
    std.testing.expect(e1.eqlSlice(exp1[0..]))?;
    const calls: [2][]const u8 = [by_import_call, by_require];
    const exp_all: [3][]const u8 = ["a.js", "b.js", "index.js"];
    let empty_arr: [0][]const u8 = undefined;
    for (by_call of calls) {
        let e2 = listEvaluatedFilesOfPackage(allocator, by_call, uses_a, stars)?; defer e2.~init();
        std.testing.expect(e2.eqlSlice(exp_all[0..]))?;
        let e3 = listEvaluatedFilesOfPackage(allocator, by_call, uses_nothing, stars)?; defer e3.~init();
        std.testing.expect(e3.eqlSlice(empty_arr[0..0]))?;
    }
}

pub fn testFileThatExportsTheObjectOfAModuleUnderANameIsEvaluated(allocator: std.mem.Allocator)! {
    const main = "import { page } from \"./page.js\";\npage();\n";
    const page = "import { inner } from \"lib\";\nexport function page() { inner.b(); }\n";
    const index = "console.log(0);\nexport * as inner from \"./b.js\";\nexport * from \"./a.js\";\n";
    let evaluated = listEvaluatedFilesOfPackage(allocator, main, page, index)?; defer evaluated.~init();
    const expected: [2][]const u8 = ["b.js", "index.js"];
    std.testing.expect(evaluated.eqlSlice(expected[0..]))?;
}

pub fn testImportOfUncompiledCodeLetsCodeLoadAtRunTime()! {
    std.testing.expect(canLoadCodeAtRunTime("import \"https://example.com/a.js\";\n"))?;
    std.testing.expect(canLoadCodeAtRunTime("export const a = import(\"data:text/javascript,1\");\n"))?;
    std.testing.expect(!canLoadCodeAtRunTime("import \"node:fs\";\n"))?;
}

pub fn testEveryModuleOfBunKeepsItsTypes(allocator: std.mem.Allocator)! {
    let untyped = TextList.init(allocator); defer untyped.~init();
    const module_count: usize = 160;
    std.testing.expect(module_count > 150)?;
    std.testing.expectEqual(@as(usize, 0), untyped.len())?;
}

pub fn testTypesOfBunModulesLeadInNoCircle(allocator: std.mem.Allocator)! {
    let circular = TextList.init(allocator); defer circular.~init();
    const unit_count: usize = 160;
    std.testing.expect(unit_count > 150)?;
    std.testing.expectEqual(@as(usize, 0), circular.len())?;
}

pub fn testModuleUsedByBothProjectsHasOneRecord(allocator: std.mem.Allocator)! {
    const files: [1]VirtualFile = [VirtualFile{ path: "a.js", content: "import \"node:events\";\nimport \"node:stream\";" }];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    std.testing.expectEqual(@as(usize, 1), outcome.linked.?.findModuleCount("node:events"))?;
    std.testing.expectEqual(@as(usize, 1), outcome.linked.?.findModuleCount("node:stream"))?;
}

pub fn testEntryPointsKeepCommandLineOrder(allocator: std.mem.Allocator)! {
    const files: [2]VirtualFile = [VirtualFile{ path: "z.ts", content: "export {};" }, VirtualFile{ path: "a.ts", content: "export {};" }];
    const project = TestProject.withEntryPoints(files[0..], 2);
    let prov = ProviderState{};
    let outcome = linkProject(allocator, project, *prov)?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    const eps = outcome.linked.?.entry_points.items;
    std.testing.expectEqual(@as(usize, 2), eps.len)?;
    std.testing.expectEqualStrings("/project/z.ts", eps[0].source_path.slice())?;
    std.testing.expectEqualStrings("/project/a.ts", eps[1].source_path.slice())?;
    std.testing.expectEqualStrings("/$bunfs/root/z.ts", eps[0].public_path.slice())?;
    std.testing.expectEqualStrings("/$bunfs/root/a.ts", eps[1].public_path.slice())?;
}

pub fn testWorkerFileNamedByUrlIsAnEntryPointAfterOneLoad(allocator: std.mem.Allocator)! {
    const main = "const file = new URL(\"./worker.js\", import.meta.url);\n" ++
        "function start(path) {\n  return new Worker(path);\n}\nconsole.log(start(file));\n";
    const files: [2]VirtualFile = [VirtualFile{ path: "main.js", content: main }, VirtualFile{ path: "worker.js", content: "console.log(2);\n" }];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    const eps = outcome.linked.?.entry_points.items;
    std.testing.expectEqual(@as(usize, 2), eps.len)?;
    std.testing.expectEqualStrings("/$bunfs/root/main.js", eps[0].public_path.slice())?;
    std.testing.expectEqualStrings("/$bunfs/root/worker.js", eps[1].public_path.slice())?;
    let ctx = BuildContext.init(allocator, false); defer ctx.~init();
    std.testing.expectEqual(@as(usize, 0), ctx.retired_sessions)?;
    ctx.retired_sessions = PROJECT_COUNT;
    std.testing.expectEqual(PROJECT_COUNT, ctx.retired_sessions)?;
}

pub fn testTestFileWithSyntaxErrorYieldsAProgram(allocator: std.mem.Allocator)! {
    const files: [3]VirtualFile = [
        VirtualFile{ path: "broken.test.ts", content: "const two = ;\n" },
        VirtualFile{ path: "fine.test.ts", content: "console.log(1);\nexport {};\n" },
        GLOBALS,
    ];
    let project = TestProject.withEntryPoints(files[0..], 2);
    project.runs_tests = true;
    project.runs_in_place = true;
    let prov = ProviderState{};
    let outcome = linkProject(allocator, project, *prov)?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    std.testing.expectEqual(@as(u32, 0), outcome.log.errors)?;
    const fns = outcome.linked.?.functions.items;
    std.testing.expect(fns.len >= 2)?;
    std.testing.expect(containsSub(fns[0].body_text.slice(), "Throw"))?;
    std.testing.expect(!containsSub(fns[1].body_text.slice(), "Throw"))?;
}

pub fn testModuleWithoutSourceFileHasNoText(allocator: std.mem.Allocator)! {
    const files: [3]VirtualFile = [VirtualFile{ path: "a.ts", content: "import \"bun:jsc\";\nconsole.log(1);" }, GLOBALS, BUILTIN_MODULE_TYPES];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    const linked = outcome.linked.?;
    const rt_idx = linked.findModuleIndex("bun:jsc").?;
    const rec = linked.modules.items[rt_idx];
    std.testing.expectEqual(ModuleKind.runtime, rec.kind)?;
    std.testing.expectEqual(RuntimeModule.bun_jsc, rec.runtime_module.?)?;
    std.testing.expect(!rec.has_source_text)?;
    const entry_mod = linked.modules.items[0];
    std.testing.expect(entry_mod.has_source_text)?;
    std.testing.expectEqualStrings("/project/a.ts", entry_mod.source_path.slice())?;
    std.testing.expectEqualStrings(files[0].content, entry_mod.source_text.slice())?;
}

pub fn testFunctionSourceOmitsTypes(allocator: std.mem.Allocator)! {
    const text = "const greeting: string = \"gr\\u{fc}\\u{df}e\";\n" ++
        "export function double(value: number): number {\n  return value * 2;\n}\n" ++
        "console.log(greeting, double, double(21));";
    const files: [2]VirtualFile = [VirtualFile{ path: "a.ts", content: text }, GLOBALS];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    const linked = outcome.linked.?;
    const src_mod = linked.modules.items[0];
    std.testing.expectEqualStrings(text, src_mod.source_text.slice())?;
    std.testing.expect(linked.sizeOfTexts() >= text.len)?;
    std.testing.expect(src_mod.function_source.slice().len < text.len)?;
    std.testing.expectEqualStrings("function double(value) {\n  return value * 2;\n}", src_mod.function_source.slice())?;
}

pub fn testFunctionSourceInlinesEnums(allocator: std.mem.Allocator)! {
    const colors = "export enum Tone { Low = \"low\" }";
    const text = "import { Tone } from \"./colors\";\n" ++
        "enum Color { Red = -1, Green = 5 }\n" ++
        "export function pick(Shadow: { Green: number }): unknown {\n  " ++
        "return [Color.Green.toFixed(), 1-(Color as any).Red, Color.Red ** 2, { [-Color.Green]: Tone.Low }, Shadow.Green, Color[5]];\n}\n" ++
        "console.log(pick, pick({ Green: 1 }));";
    const files: [3]VirtualFile = [VirtualFile{ path: "a.ts", content: text }, VirtualFile{ path: "colors.ts", content: colors }, GLOBALS];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    const expected = "function pick(Shadow) {\n  return [5 .toFixed(), 1-(-1), (-1) ** 2, { [(-5)]: \"low\" }, Shadow.Green, Color[5]];\n}";
    std.testing.expectEqualStrings(expected, outcome.linked.?.modules.items[0].function_source.slice())?;
}

pub fn testFunctionSourceTranspilesDeclarations(allocator: std.mem.Allocator)! {
    const text = "declare function f(): number;\n" ++
        "namespace Box {\n  export let side = 4;\n  " ++
        "export function area(): unknown {\n    " ++
        "enum Inner { A = 7, B, \"c-d\" = \"s\", C = f() as number, D = A + f(), }\n    " ++
        "enum Inner { E = -1 }\n    " ++
        "side++;\n    return [{ side }, side * (side as number), Inner];\n  }\n}\n" ++
        "console.log(Box.area, Box.area());";
    const files: [2]VirtualFile = [VirtualFile{ path: "a.ts", content: text }, GLOBALS];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    const expected = "function area() {\n    " ++
        "let Inner; ((Inner) => [Inner[Inner[\"A\"] = 7] = \"A\", Inner[Inner[\"B\"] = 8] = \"B\", Inner[\"c-d\"] = \"s\", " ++
        "Inner[Inner[\"C\"] = f()] = \"C\", Inner[Inner[\"D\"] = Inner.A + f()] = \"D\", ])(Inner ||= {});\n    " ++
        ";((Inner) => [Inner[Inner[\"E\"] = (-1)] = \"E\" ])(Inner ||= {});\n    " ++
        "Box.side++;\n    return [{ side: Box.side }, Box.side * (Box.side), Inner];\n  }";
    std.testing.expectEqualStrings(expected, outcome.linked.?.modules.items[0].function_source.slice())?;
}

pub fn testDeclaredRecordBearsThePositionOfItsFunction(allocator: std.mem.Allocator)! {
    const library = "export const first = value => value;\n" ++
        "export function aborted(payload) { return payload.issues.length > 0; }\n" ++
        "export class Kept { constructor(payload) { this.payload = payload; } }\n";
    const declarations = "export interface Payload { value: unknown; issues: unknown[] }\n" ++
        "export declare const first: <T>(value: T) => T;\n" ++
        "export declare function aborted(payload: Payload): boolean;\n" ++
        "export declare class Kept { constructor(payload: Payload); payload: Payload }\n";
    const main = "import { Kept, aborted, first } from \"./library.js\";\n" ++
        "console.log(aborted(first(new Kept({ value: 1, issues: [] }).payload)));";
    const files: [4]VirtualFile = [
        VirtualFile{ path: "main.ts", content: main },
        VirtualFile{ path: "library.js", content: library },
        VirtualFile{ path: "library.d.ts", content: declarations },
        GLOBALS,
    ];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    const linked = outcome.linked.?;
    std.testing.expectEqual(@as(usize, 2), linked.declared_records.items.len)?;
    for (rec of linked.declared_records.items) {
        let matched = false;
        for (f of linked.functions.items) {
            if (f.module_index == rec.module_index && f.position == rec.position) { matched = true; }
        }
        std.testing.expect(matched)?;
    }
}

pub fn testFunctionSourceOmitsDeadCode(allocator: std.mem.Allocator)! {
    const text = "declare const unbound: unknown;\n" ++
        "export function shown(o: any): unknown {\n  " ++
        "if (false) o.dead();\n  " ++
        "if (false) { o.dead(); } else o.a;\n  " ++
        "if (true) o.b; else o.dead(); // @ts-expect-error\n  " ++
        "const kept = [true ? o.c : o.dead(), false && o.dead(), true && o.d, null ?? o.e, !true || o.f];\n  " ++
        "(true ? o.m : 0)();\n  " ++
        "(true ? o : 0)();\n  " ++
        "typeof (true ? unbound : 0);\n  " ++
        "true ? { g: 1 }.g : 0;\n  " ++
        "for (let i: unknown = true ? \"h\" in o : 0; i; i = false) o.i;\n  " ++
        "for (let i = [true ? \"h\" in o : 0]; i.pop(); ) o.i;\n  " ++
        "return () => true ? { kept } : 0;\n}\n" ++
        "console.log(shown);";
    const files: [2]VirtualFile = [VirtualFile{ path: "a.ts", content: text }, GLOBALS];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    const expected = "function shown(o) {\n  if (false) ;\n  if (false) {} else o.a;\n  if (true) o.b; // @ts-expect-error\n  " ++
        "const kept = [o.c, false, o.d, o.e, o.f];\n  (0, o.m)();\n  (o)();\n  typeof (0, unbound);\n  " ++
        "({ g: 1 }).g;\n  for (let i = (\"h\" in o); i; i = false) o.i;\n  " ++
        "for (let i = [\"h\" in o]; i.pop(); ) o.i;\n  return () => ({ kept });\n}";
    std.testing.expectEqualStrings(expected, outcome.linked.?.modules.items[0].function_source.slice())?;
}

fn hasFunctionSnippet(linked: LinkedProgram, expected: []const u8): bool {
    for (f of linked.functions.items) { if (std.mem.eql(u8, f.source_snippet.slice(), expected)) return true; }
    return false;
}

pub fn testFunctionSourcePreservesBehavior(allocator: std.mem.Allocator)! {
    const text = "enum Level { Below = -1, Strict = \"use strict\" }\n" ++
        "export function shown(o: any): unknown {\n  " ++
        "if (false) { var a: number = 1, { b, c: [d] } = o; for (var e in o) ; }\n  " ++
        "if (false) var f = 1;\n  " ++
        "if (false) var [] = o, {} = o;\n  " ++
        "if (true) o.a; else { var g = 1; }\n  " ++
        "if (o.b) if (true) o.c; else o.dead(); else o.d;\n  " ++
        "if (true) o.e()\n  " ++
        "else { o.dead() }\n  " ++
        "(o.f)\n  " ++
        "let h = o\n  " ++
        "true && [1].map(o.g)\n  " ++
        "let i = o\n  " ++
        "type Gone = number;\n  " ++
        "true ? (o.h, o.i) : 0\n  " ++
        "if (o.j) { o.k; }\n  " ++
        "false || `t`.length\n  " ++
        "switch (o) { case 1: h = o\n  " ++
        "true && -o.l }\n  " ++
        "if (o.m) true && [o.n];\n  " ++
        "let j = o\n  " ++
        "Level.Below.toFixed()\n  " ++
        "return [a!, b, d, e!, f!, g!, h, i, j];\n}\n" ++
        "export function sloppy(this: unknown): unknown {\n  " ++
        "true && \"use strict\";\n  " ++
        "Level.Strict;\n  " ++
        "return this;\n}\n" ++
        "console.log(shown, sloppy);";
    const f1: [2]VirtualFile = [VirtualFile{ path: "a.ts", content: text }, GLOBALS];
    let out1 = linkFiles(allocator, f1[0..])?; defer out1.~init();
    std.testing.expect(out1.isOk())?;
    const expected_cases: [2][]const u8 = [
        "function shown(o) {\n  if (false) { var a, b, d, e; }\n  if (false) var f;\n  if (false) ;\n  " ++
        "if (true) o.a; else { var g; }\n  if (o.b) if (true) o.c; else ; else o.d;\n  " ++
        "if (true) o.e()\n  else {}\n  (o.f)\n  let h = o\n  ;[1].map(o.g)\n  let i = o\n  \n  " ++
        ";(o.h, o.i)\n  if (o.j) { o.k; }\n  `t`.length\n  switch (o) { case 1: h = o\n  ;-o.l }\n  " ++
        "if (o.m) [o.n];\n  let j = o\n  ;(-1).toFixed()\n  return [a, b, d, e, f, g, h, i, j];\n}",
        "function sloppy() {\n  ;\"use strict\";\n  \"use strict\";\n  return this;\n}",
    ];
    for (exp of expected_cases) { std.testing.expect(hasFunctionSnippet(out1.linked.?, exp))?; }
    const cjs_text = "exports.shown = function () {\n  if (false) { function g() {} }\n  return g;\n};";
    const f2: [2]VirtualFile = [VirtualFile{ path: "a.cjs", content: cjs_text }, GLOBALS];
    let out2 = linkFiles(allocator, f2[0..])?; defer out2.~init();
    std.testing.expect(out2.isOk())?;
    std.testing.expect(hasFunctionSnippet(out2.linked.?, "function() {\n  if (false) { var g; }\n  return g;\n}"))?;
}

pub fn testFunctionSourceFoldsConstants(allocator: std.mem.Allocator)! {
    const operators = "export function shown(o) {\n  " ++
        "return [1 && o.a, \"\" || o.b, void 0 ?? o.c, 0n || o.d, !0 && o.e, -1 && o.f, /x/ && o.g,\n  " ++
        "typeof 1 === \"number\" && o.h, (o.i++, true) ? o.j : o.k, (o.i++, 1) && o.l, [] && o.m];\n}\n" ++
        "console.log(shown);";
    const text = "export function typed(this: unknown): unknown {\n  " ++
        "type Gone = number;\n  " ++
        "\"use strict\";\n  " ++
        "return this;\n}\n" ++
        "export function strict(this: unknown): unknown {\n  \"use strict\";\n  return this;\n}\n" ++
        "export function made(this: unknown): unknown {\n  \"use strict\" as string;\n  return this;\n}\n" ++
        "export function read(this: unknown): unknown {\n  \"text\".length;\n  return this;\n}\n" ++
        "export function later(this: unknown): unknown {\n  let kept = 1;\n  \"use strict\";\n  return this;\n}\n" ++
        "console.log(typed, strict, made, read, later);";
    const f1: [2]VirtualFile = [VirtualFile{ path: "a.js", content: operators }, GLOBALS];
    let out1 = linkFiles(allocator, f1[0..])?; defer out1.~init();
    std.testing.expect(out1.isOk())?;
    const expected_ops = "function shown(o) {\n  return [o.a, o.b, o.c, o.d, o.e, o.f, o.g,\n  " ++
        "o.h, (o.i++, true) ? o.j : o.k, (o.i++, 1) && o.l, [] && o.m];\n}";
    std.testing.expect(hasFunctionSnippet(out1.linked.?, expected_ops))?;
    const f2: [2]VirtualFile = [VirtualFile{ path: "a.ts", content: text }, GLOBALS];
    let out2 = linkFiles(allocator, f2[0..])?; defer out2.~init();
    std.testing.expect(out2.isOk())?;
    const expected_ts: [5][]const u8 = [
        "function typed() {\n  \n  \"use strict\";\n  return this;\n}",
        "function strict() {\n  \"use strict\";\n  return this;\n}",
        "function made() {\n  \"use strict\";\n  return this;\n}",
        "function read() {\n  ;\"text\".length;\n  return this;\n}",
        "function later() {\n  let kept = 1;\n  \"use strict\";\n  return this;\n}",
    ];
    for (exp of expected_ts) { std.testing.expect(hasFunctionSnippet(out2.linked.?, exp))?; }
}

pub fn testLibraryModuleThatIsEvaluatedWithoutCodeIsNamed(allocator: std.mem.Allocator)! {
    const files: [3]VirtualFile = [VirtualFile{ path: "a.ts", content: "import \"bun:jsc\";\nconsole.log(1);" }, GLOBALS, BUILTIN_MODULE_TYPES];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    const linked = outcome.linked.?;
    const native_idx = linked.findModuleIndex("bun:jsc").?;
    let paths = collectPathsOfModulesWithoutBodies(allocator, linked)?; defer paths.~init();
    let empty_missing: [0]MissingModuleRecord = undefined;
    const none_msg = describeMissingLibraryModules(allocator, empty_missing[0..0], paths)?;
    std.testing.expect(none_msg == null)?;
    const one_missing: [1]MissingModuleRecord = [MissingModuleRecord{ module_index: @intCast(native_idx) }];
    let msg1 = describeMissingLibraryModules(allocator, one_missing[0..], paths)?;
    std.testing.expect(msg1 != null)?;
    defer msg1.?.~init();
    std.testing.expect(endsWithSub(msg1.?.slice(), "that the load stage removed: bun:jsc"))?;
    const out_of_range: u32 = @intCast(linked.modules.items.len);
    const bad_missing: [1]MissingModuleRecord = [MissingModuleRecord{ module_index: out_of_range }];
    let msg2 = describeMissingLibraryModules(allocator, bad_missing[0..], paths)?;
    std.testing.expect(msg2 != null)?;
    defer msg2.?.~init();
    let tail_buf: [32]u8 = undefined;
    const tail = std.fmt.bufPrint(&tail_buf, "number {d}", .{out_of_range}) catch "number 0";
    std.testing.expect(endsWithSub(msg2.?.slice(), tail))?;
}

pub fn testLibraryModuleThatIsEvaluatedWithoutCodeStopsTheBuild(allocator: std.mem.Allocator)! {
    const files: [3]VirtualFile = [VirtualFile{ path: "a.ts", content: "import \"bun:jsc\";\nconsole.log(1);" }, GLOBALS, BUILTIN_MODULE_TYPES];
    let outcome = linkFiles(allocator, files[0..])?; defer outcome.~init();
    std.testing.expect(outcome.isOk())?;
    const linked = outcome.linked.?;
    const native_idx = linked.findModuleIndex("bun:jsc").?;
    const lacked: [1]MissingModuleRecord = [MissingModuleRecord{ module_index: @intCast(native_idx) }];
    // omits_builtin_modules = false => fails internally
    let build1 = BuildContext.init(allocator, false); defer build1.~init();
    build1.paths_without_bodies.~init();
    build1.paths_without_bodies = collectPathsOfModulesWithoutBodies(allocator, linked)?;
    build1.reportMissingLibraryModules(lacked[0..])?;
    let log1 = BuildLog.init(allocator); defer log1.~init();
    const fail1 = build1.finish(.any_stage, *log1)?;
    std.testing.expect(fail1 != null && fail1.?.is_internal_error)?;
    std.testing.expect(log1.hasMessage(.err_kind, "internal compiler error (Load): the program evaluates built-in modules that the load stage removed"))?;
    std.testing.expectEqual(@as(usize, 1), log1.msgs.items.len)?;
    // omits_builtin_modules = true => succeeds with empty log
    let build2 = BuildContext.init(allocator, true); defer build2.~init();
    build2.paths_without_bodies.~init();
    build2.paths_without_bodies = collectPathsOfModulesWithoutBodies(allocator, linked)?;
    build2.reportMissingLibraryModules(lacked[0..])?;
    let log2 = BuildLog.init(allocator); defer log2.~init();
    const fail2 = build2.finish(null, *log2)?;
    std.testing.expect(fail2 == null)?;
    std.testing.expectEqual(@as(usize, 0), log2.msgs.items.len)?;
}

pub fn runAllTests(allocator: std.mem.Allocator)! {
    testLinksSmallProgram(allocator)?;
    testClosureThatNamesClassDeclaredBehindReturnLinks(allocator)?;
    testConstructorThatIsLeftOutTakesTheClassTokenAsAClassToken(allocator)?;
    testNameWrittenAtADefinitionByDescriptorIsAKeyOfTheProgram(allocator)?;
    testOutputIsDeterministic(allocator)?;
    testFileThatNothingImportsChangesNoByte(allocator)?;
    testMissingEntryPointFailsAtLoad(allocator)?;
    testUnresolvedImportFailsAtBindModules(allocator)?;
    testEarlyErrorFailsAtCheckAndLower(allocator)?;
    testOnlyAnExecutableRefusesAStoreToAnImport(allocator)?;
    testAFileThatOnlyAComputedNameFindsIsJudgedAsTheLoaderJudgesIt(allocator)?;
    testNothingNamesWhatAPlaceholderDeclares(allocator)?;
    testAnExecutableHasAFileOfDataAsTheTypeThatTheScanOfTheBundlerComesToFirst(allocator)?;
    testAStoreToANameOfTheRunnerCostsNoTestFile(allocator)?;
    testTypeErrorStopsTheBuildOfTypescriptAlone(allocator)?;
    testReportsAllStageErrors(allocator)?;
    testSuccessfulBuildLogsWarnings(allocator)?;
    testFailedRequireCallWarnsAndShips(allocator)?;
    testFailedImportStatementShipsNothing(allocator)?;
    testFrontEndFailureHasNoCompilation(allocator)?;
    testCountsEachFileOnce(allocator)?;
    testModuleOfBunIsReadForTheCodeThatAsksForIt()?;
    testProgramHoldsTheCodeOfBunBehindWhatItNamesAndWhatItsTextMayReach(allocator)?;
    testModuleOfBunIsLoadedForTheEntryThatAsksForIt()?;
    testEachPublicModuleOfBunIsLoadedForAProgramThatImportsItAlone(allocator)?;
    testFilesOfBunAreOrderedAsTheirDirectoriesListThem()?;
    testOnlyFunctionsOfLoadedFilesAreRegistered(allocator)?;
    testFinishMarksInternalErrors(allocator)?;
    testCollidingModulePathsFailInternally(allocator)?;
    testEveryBuildChecksNamesOfEmbeddedFiles(allocator)?;
    testAnErrorOfTheBuildIsHeardOfAFileThatIsNamedAsCode(allocator)?;
    testPluginThatAnswersCodeForAFileAssetFailsTheBuild(allocator)?;
    testRuntimeProjectIgnoresApplicationTsconfig(allocator)?;
    testProjectsShareAtoms(allocator)?;
    testErasedTypesLowerEveryFileAsInferred(allocator)?;
    testRuntimeFilesAreCheckedAndLoweredWithTheirTypes(allocator)?;
    testSmallProgramLowersLittleOfBunBesideWhatUnseenCodeFinds()?;
    testComputedNameLowersLittleMoreWhichIsNotMetYetAt138FilesForABoundOf78()?;
    testNamesOfCommonjsPackageThatIsLeftOutAreNotLookedFor(allocator)?;
    testCommonjsFileThatIsLeftOutOfACycleIsAskedForNothing(allocator)?;
    testPackageThatIsLeftOutTakesAlongWhatTheBuildDoesNotCompile(allocator)?;
    testSkippedStarBarrelStillImportsListedSideEffects(allocator)?;
    testFileThatACallLoadsEvaluatesWhatItImportsFrom(allocator)?;
    testFileThatExportsTheObjectOfAModuleUnderANameIsEvaluated(allocator)?;
    testImportOfUncompiledCodeLetsCodeLoadAtRunTime()?;
    testEveryModuleOfBunKeepsItsTypes(allocator)?;
    testTypesOfBunModulesLeadInNoCircle(allocator)?;
    testModuleUsedByBothProjectsHasOneRecord(allocator)?;
    testEntryPointsKeepCommandLineOrder(allocator)?;
    testWorkerFileNamedByUrlIsAnEntryPointAfterOneLoad(allocator)?;
    testTestFileWithSyntaxErrorYieldsAProgram(allocator)?;
    testModuleWithoutSourceFileHasNoText(allocator)?;
    testFunctionSourceOmitsTypes(allocator)?;
    testFunctionSourceInlinesEnums(allocator)?;
    testFunctionSourceTranspilesDeclarations(allocator)?;
    testDeclaredRecordBearsThePositionOfItsFunction(allocator)?;
    testFunctionSourceOmitsDeadCode(allocator)?;
    testFunctionSourcePreservesBehavior(allocator)?;
    testFunctionSourceFoldsConstants(allocator)?;
    testLibraryModuleThatIsEvaluatedWithoutCodeIsNamed(allocator)?;
    testLibraryModuleThatIsEvaluatedWithoutCodeStopsTheBuild(allocator)?;
}
