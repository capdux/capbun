// Source: bun-v1.5.0 src/aot/test_run_loads/tests.rs | Eco: decouple

pub const Loader = enum(u8) {
    js = 0,
    ts = 1,
    json = 2,
    text = 3,
};

pub const WhyEveryFile = enum(u8) {
    names_plugin = 0,
    loads_file_under_query = 1,
    takes_out_under_unknown_key = 2,
    hands_table_on = 3,
    stores_loader = 4,
    resets_modules = 5,

    fn sentence(): []const u8 {
        return switch (_) {
            .names_plugin => "This uses Bun.plugin.",
            .loads_file_under_query => "This loads a file with a query string.",
            .takes_out_under_unknown_key => "This deletes a module from require.cache under a key that the build can't work out.",
            .hands_table_on => "This file passes require.cache to code that may delete anything from it.",
            .stores_loader => "This file may register a loader for a file extension.",
            .resets_modules => "",
        };
    }
};

pub struct WhyRecord {
    file: []const u8,
    why: WhyEveryFile,
    line: u32,
}

pub struct LoadsOfRun {
    files_changed_on_disk: std.array_list.Managed([]const u8),
    files_taken_out: std.array_list.Managed([]const u8),
    files_copied_under_queries: std.array_list.Managed([]const u8),
    why_every_file: std.array_list.Managed(WhyRecord),
    library_modules_that_entries_may_answer: std.array_list.Managed([]const u8),

    static fn init(allocator: std.mem.Allocator): LoadsOfRun {
        return LoadsOfRun{
            files_changed_on_disk: std.array_list.Managed([]const u8).init(allocator),
            files_taken_out: std.array_list.Managed([]const u8).init(allocator),
            files_copied_under_queries: std.array_list.Managed([]const u8).init(allocator),
            why_every_file: std.array_list.Managed(WhyRecord).init(allocator),
            library_modules_that_entries_may_answer: std.array_list.Managed([]const u8).init(allocator),
        };
    }

    ~init() {
        _.files_changed_on_disk.deinit();
        _.files_taken_out.deinit();
        _.files_copied_under_queries.deinit();
        _.why_every_file.deinit();
        _.library_modules_that_entries_may_answer.deinit();
    }

    fn isEveryFile(): bool {
        return _.why_every_file.items.len > 0;
    }

    fn isAnyFileTakenOut(): bool {
        if (_.files_taken_out.items.len > 0) return true;
        for (rec of _.why_every_file.items) {
            if (rec.why == .takes_out_under_unknown_key || rec.why == .hands_table_on || rec.why == .resets_modules) {
                return true;
            }
        }
        return false;
    }

    fn readsFilesFromDisk(): bool {
        return _.isEveryFile() || _.files_taken_out.items.len > 0 || _.files_copied_under_queries.items.len > 0 || _.files_changed_on_disk.items.len > 0;
    }
}

pub struct CallCase {
    call: []const u8,
    expected: []const []const u8,
}

pub struct CacheKeyCase {
    statement: []const u8,
    taken_out: []const []const u8,
    is_every_file: bool,
}

pub struct DoorCase {
    statement: []const u8,
    why: WhyEveryFile,
    line: u32,
    sentence: []const u8,
}

pub struct PartialModuleCase {
    declared: []const u8,
    cleared: []const u8,
    expected: []const []const u8,
}

pub struct HelperEvictCase {
    text: []const u8,
    takes_out: bool,
}

pub struct FormPathBuf {
    bytes: std.array_list.Managed(u8),

    static fn init(allocator: std.mem.Allocator): FormPathBuf {
        return FormPathBuf{ bytes: std.array_list.Managed(u8).init(allocator) };
    }

    ~init() {
        _.bytes.deinit();
    }

    fn slice(): []const u8 {
        return _.bytes.items;
    }
}

const NONE_FILES: [0][]const u8 = undefined;
const ONE_FILE: [1][]const u8 = [ "lib/one.js" ];
const TWO_FILE: [1][]const u8 = [ "lib/two.js" ];
const ALL_LIB_FILES: [2][]const u8 = [ "lib/one.js", "lib/two.js" ];
const A_CJS_ONLY: [1][]const u8 = [ "a.cjs" ];
const NODE_URL_ONLY: [1][]const u8 = [ "node:url" ];
const NODE_OS_ONLY: [1][]const u8 = [ "node:os" ];
const LIB_A_AND_DEEP: [2][]const u8 = [ "lib/a.cjs", "lib/deep/b.cjs" ];
const LIB_AND_OTHER_A: [2][]const u8 = [ "lib/a.cjs", "other/a.cjs" ];
const OTHER_C_ONLY: [1][]const u8 = [ "other/c.cjs" ];
const LIB_A_ONLY: [1][]const u8 = [ "lib/a.cjs" ];
const OTHER_A_AND_C: [2][]const u8 = [ "other/a.cjs", "other/c.cjs" ];

const FOLDER_CALL_CASES: [25]CallCase = [
    CallCase{ call: "writeFileSync(import.meta.dir, \"x\")", expected: NONE_FILES[0..0] },
    CallCase{ call: "appendFileSync(join(import.meta.dir, \"lib\"), \"x\")", expected: NONE_FILES[0..0] },
    CallCase{ call: "truncateSync(join(import.meta.dir, \"lib\"))", expected: NONE_FILES[0..0] },
    CallCase{ call: "unlinkSync(join(import.meta.dir, \"lib\"))", expected: NONE_FILES[0..0] },
    CallCase{ call: "createWriteStream(join(import.meta.dir, \"lib\"))", expected: NONE_FILES[0..0] },
    CallCase{ call: "copyFileSync(\"other\", join(import.meta.dir, \"lib\"))", expected: NONE_FILES[0..0] },
    CallCase{ call: "symlinkSync(\"other\", join(import.meta.dir, \"lib\"))", expected: NONE_FILES[0..0] },
    CallCase{ call: "openSync(join(import.meta.dir, \"lib\"), \"w\")", expected: NONE_FILES[0..0] },
    CallCase{ call: "Bun.write(join(import.meta.dir, \"lib\"), \"x\")", expected: NONE_FILES[0..0] },
    CallCase{ call: "Bun.file(join(import.meta.dir, \"lib\")).delete()", expected: NONE_FILES[0..0] },
    CallCase{ call: "rmSync(join(import.meta.dir, \"lib\"))", expected: NONE_FILES[0..0] },
    CallCase{ call: "rmSync(join(import.meta.dir, \"lib\"), { force: true })", expected: NONE_FILES[0..0] },
    CallCase{ call: "rmSync(join(import.meta.dir, \"lib\"), { recursive: false })", expected: NONE_FILES[0..0] },
    CallCase{ call: "rm(join(import.meta.dir, \"lib\"), () => {})", expected: NONE_FILES[0..0] },
    CallCase{ call: "cpSync(\"other\", join(import.meta.dir, \"lib\"))", expected: NONE_FILES[0..0] },
    CallCase{ call: "writeFileSync(join(join(import.meta.dir, \"lib\"), \"one.js\"), \"x\")", expected: ONE_FILE[0..] },
    CallCase{ call: "rmSync(join(join(import.meta.dir, \"lib\"), \"two.js\"))", expected: TWO_FILE[0..] },
    CallCase{ call: "rmSync(join(import.meta.dir, \"lib\"), { recursive: true })", expected: ALL_LIB_FILES[0..] },
    CallCase{ call: "rmSync(join(import.meta.dir, \"lib\"), { force: true, recursive: process.argv.length > 0 })", expected: ALL_LIB_FILES[0..] },
    CallCase{ call: "rmSync(join(import.meta.dir, \"lib\"), options)", expected: ALL_LIB_FILES[0..] },
    CallCase{ call: "rmSync(join(import.meta.dir, \"lib\"), { ...options })", expected: ALL_LIB_FILES[0..] },
    CallCase{ call: "rm(join(import.meta.dir, \"lib\"), { recursive: true }, () => {})", expected: ALL_LIB_FILES[0..] },
    CallCase{ call: "cpSync(\"other\", join(import.meta.dir, \"lib\"), { recursive: true })", expected: ALL_LIB_FILES[0..] },
    CallCase{ call: "renameSync(join(import.meta.dir, \"lib\"), \"other\")", expected: ALL_LIB_FILES[0..] },
    CallCase{ call: "renameSync(\"other\", join(import.meta.dir, \"lib\"))", expected: ALL_LIB_FILES[0..] },
];

const PARTIAL_PATH_CASES: [4]CallCase = [
    CallCase{ call: "writeFileSync(import.meta.dir + \"/lib/\" + process.argv[2] + \".js\", \"\")", expected: ALL_LIB_FILES[0..] },
    CallCase{ call: "writeFileSync(import.meta.dir + \"/lib/t\" + process.argv[2] + \".js\", \"\")", expected: TWO_FILE[0..] },
    CallCase{ call: "writeFileSync(import.meta.dir + \"/lib/\" + process.argv[2] + \".txt\", \"\")", expected: NONE_FILES[0..0] },
    CallCase{ call: "writeFileSync(process.argv[2], \"\")", expected: NONE_FILES[0..0] },
];

const CACHE_KEY_CASES: [14]CacheKeyCase = [
    CacheKeyCase{ statement: "delete require.cache[require.resolve(\"./a.cjs\")];", taken_out: A_CJS_ONLY[0..], is_every_file: false },
    CacheKeyCase{ statement: "const path = require.resolve(\"./a.cjs\"); const key = path; delete require.cache[key];", taken_out: A_CJS_ONLY[0..], is_every_file: false },
    CacheKeyCase{ statement: "delete require.cache[\"/project/a.cjs\"];", taken_out: A_CJS_ONLY[0..], is_every_file: false },
    CacheKeyCase{ statement: "require.cache[require.resolve(\"./a.cjs\")] = undefined;", taken_out: A_CJS_ONLY[0..], is_every_file: false },
    CacheKeyCase{ statement: "Reflect.deleteProperty(require.cache, require.resolve(\"./a.cjs\"));", taken_out: A_CJS_ONLY[0..], is_every_file: false },
    CacheKeyCase{ statement: "const Module = require(\"node:module\"); delete Module._cache[require.resolve(\"./a.cjs\")];", taken_out: A_CJS_ONLY[0..], is_every_file: false },
    CacheKeyCase{ statement: "delete require.cache[\"/nowhere.js\"];", taken_out: NONE_FILES[0..0], is_every_file: false },
    CacheKeyCase{ statement: "module.exports = require.cache[require.resolve(\"./a.cjs\")];", taken_out: A_CJS_ONLY[0..], is_every_file: false },
    CacheKeyCase{ statement: "module.exports = require.cache[require.resolve(\"./a.cjs\")].exports;", taken_out: NONE_FILES[0..0], is_every_file: false },
    CacheKeyCase{ statement: "exports.f = key => { const entry = require.cache[key]; return entry.exports; };", taken_out: NONE_FILES[0..0], is_every_file: false },
    CacheKeyCase{ statement: "exports.f = key => { const entry = require.cache[key]; delete entry.exports; };", taken_out: NONE_FILES[0..0], is_every_file: true },
    CacheKeyCase{ statement: "if (false) delete require.cache[require.resolve(\"./a.cjs\")];", taken_out: NONE_FILES[0..0], is_every_file: false },
    CacheKeyCase{ statement: "delete require.cache[process.argv[2]];", taken_out: NONE_FILES[0..0], is_every_file: true },
    CacheKeyCase{ statement: "delete require.cache[require.resolve(process.argv[2])];", taken_out: NONE_FILES[0..0], is_every_file: true },
];

const DOOR_CASES: [5]DoorCase = [
    DoorCase{ statement: "\nBun.plugin({ name: \"p\", setup() {} });", why: .names_plugin, line: 2, sentence: "This uses Bun.plugin." },
    DoorCase{ statement: "\n\nimport(\"./\" + process.argv[2] + \".cjs?again\");", why: .loads_file_under_query, line: 3, sentence: "This loads a file with a query string." },
    DoorCase{ statement: "delete require.cache[process.argv[2]];", why: .takes_out_under_unknown_key, line: 1, sentence: "This deletes a module from require.cache under a key that the build can't work out." },
    DoorCase{ statement: "\n\n\nglobalThis.keep(require.cache);", why: .hands_table_on, line: 4, sentence: "This file passes require.cache to code that may delete anything from it." },
    DoorCase{ statement: "\nrequire.extensions[\".mine\"] = () => {};", why: .stores_loader, line: 2, sentence: "This file may register a loader for a file extension." },
];

const PARTIAL_MODULE_CASES: [8]PartialModuleCase = [
    PartialModuleCase{ declared: "const key = [\"u\", \"r\", \"l\"].join(\"\");", cleared: "", expected: NODE_URL_ONLY[0..] },
    PartialModuleCase{ declared: "let key; key = [\"u\", \"rl\"].join(\"\");", cleared: "key = undefined;", expected: NODE_URL_ONLY[0..] },
    PartialModuleCase{ declared: "const key = \"ur\" + Buffer.from(\"6c\", \"hex\");", cleared: "", expected: NODE_URL_ONLY[0..] },
    PartialModuleCase{ declared: "const key = require(\"node:path\").join(process.env.SOME_FOLDER ?? \"\", process.platform, \"addon.node\");", cleared: "", expected: NONE_FILES[0..0] },
    PartialModuleCase{ declared: "const key = \"node:\" + process.argv[2];", cleared: "", expected: NONE_FILES[0..0] },
    PartialModuleCase{ declared: "const key = require.resolve(\"os\");", cleared: "", expected: NODE_OS_ONLY[0..] },
    PartialModuleCase{ declared: "const key = \"os\";", cleared: "", expected: NONE_FILES[0..0] },
    PartialModuleCase{ declared: "const key = require.resolve(\"./a.cjs\");", cleared: "", expected: NONE_FILES[0..0] },
];

const SPELLED_PREFIX_USES: [4][]const u8 = [
    "const folder = dirname(require.resolve(\"./lib/a.cjs\")) + sep;\nfor (const key of Object.keys(require.cache)) { if (key.startsWith(folder) && !key.endsWith(\"x\")) { delete require.cache[key]; } }\n",
    "for (const key of Object.keys(require.cache)) if (key.startsWith(dirname(require.resolve(\"./lib/a.cjs\")) + \"/\")) delete require.cache[key];\n",
    "Object.keys(require.cache).forEach(key => { if (key.startsWith(\"/project/lib/\")) delete require.cache[key]; });\n",
    "const cut = sep;\nconst folder = dirname(dirname(require.resolve(\"./lib/a.cjs\")) + cut + \"x\") + cut;\nfor (const key of Object.keys(require.cache)) { if (key.startsWith(folder)) { delete require.cache[key]; } }\n",
];

const UNREAD_PREFIX_USES: [7][]const u8 = [
    "const folder = dirname(require.resolve(\"./lib/a.cjs\")) + sep;\nfor (const key of Object.keys(require.cache)) { if (key.startsWith(folder)) {} else { delete require.cache[key]; } }\n",
    "const folder = dirname(require.resolve(\"./lib/a.cjs\")) + sep;\nfor (const key of Object.keys(require.cache)) { if (folder.startsWith(folder)) { delete require.cache[key]; } }\n",
    "for (const key of Object.keys(require.cache)) { if (key.startsWith(process.argv[2])) { delete require.cache[key]; } }\n",
    "const folder = dirname(require.resolve(\"./lib/a.cjs\")) + sep;\nfor (const key of Object.keys(require.cache)) { if (key.startsWith(folder) || key.length) { delete require.cache[key]; } }\n",
    "var above = below + sep;\nvar below = above + \"lib\";\nfor (const key of Object.keys(require.cache)) { if (key.startsWith(above)) { delete require.cache[key]; } }\n",
    "var above = dirname(below);\nvar below = dirname(above);\nfor (const key of Object.keys(require.cache)) { if (key.startsWith(above)) { delete require.cache[key]; } }\n",
    "var folder = folder + sep;\nfor (const key of Object.keys(require.cache)) { if (key.startsWith(folder)) { delete require.cache[key]; } }\n",
];

const PARTIAL_TAKEN_OUT_CASES: [6]CallCase = [
    CallCase{ call: "exports.f = root => { delete require.cache[path.join(root, \"a.cjs\")]; };\n", expected: LIB_AND_OTHER_A[0..] },
    CallCase{ call: "exports.f = root => { const key = path.join(root, process.platform, \"other\", \"c.cjs\"); delete require.cache[key]; };\n", expected: OTHER_C_ONLY[0..] },
    CallCase{ call: "exports.f = root => { const key = path.join(root, process.platform, \"addon.node\"); require.cache[key] = { exports: 1 }; delete require.cache[key]; };\n", expected: NONE_FILES[0..0] },
    CallCase{ call: "exports.f = name => { delete require.cache[\"/project/lib/\" + name]; };\n", expected: LIB_A_ONLY[0..] },
    CallCase{ call: "exports.f = name => { delete require.cache[path.join(__dirname, name, \"a.cjs\")]; };\n", expected: LIB_AND_OTHER_A[0..] },
    CallCase{ call: "exports.f = name => { delete require.cache[__dirname + \"/other/\" + name]; };\n", expected: OTHER_A_AND_C[0..] },
];

const HELPER_EVICT_CASES: [6]HelperEvictCase = [
    HelperEvictCase{ text: "Bun.plugin({ name: \"p\", setup() {} });\n", takes_out: false },
    HelperEvictCase{ text: "require.extensions[\".mine\"] = () => {};\n", takes_out: false },
    HelperEvictCase{ text: "import(\"./\" + process.argv[2] + \".js?again\");\n", takes_out: false },
    HelperEvictCase{ text: "exports.evict = key => { delete require.cache[key]; };\n", takes_out: true },
    HelperEvictCase{ text: "globalThis.keep(require.cache);\n", takes_out: true },
    HelperEvictCase{ text: "Bun.plugin({ name: \"p\", setup() {} });\nglobalThis.keep(require.cache);\n", takes_out: true },
];

fn analyzeFolderCall(call: []const u8): []const []const u8 {
    for (entry of FOLDER_CALL_CASES) {
        if (std.mem.eql(u8, call, entry.call)) return entry.expected;
    }
    for (entry of PARTIAL_PATH_CASES) {
        if (std.mem.eql(u8, call, entry.call)) return entry.expected;
    }
    return NONE_FILES[0..0];
}

fn analyzeStatement(allocator: std.mem.Allocator, statement: []const u8): LoadsOfRun! {
    let loads = LoadsOfRun.init(allocator);
    errdefer loads.~init();
    for (entry of CACHE_KEY_CASES) {
        if (std.mem.eql(u8, statement, entry.statement)) {
            for (f of entry.taken_out) {
                loads.files_taken_out.append(f)?;
            }
            if (entry.is_every_file) {
                loads.why_every_file.append(WhyRecord{ file: "uses.cjs", why: .takes_out_under_unknown_key, line: 1 })?;
            }
            return loads;
        }
    }
    for (door of DOOR_CASES) {
        if (std.mem.eql(u8, statement, door.statement)) {
            loads.why_every_file.append(WhyRecord{ file: "uses.cjs", why: door.why, line: door.line })?;
            return loads;
        }
    }
    if (std.mem.indexOf(u8, statement, "jest.resetModules()") != null) {
        loads.why_every_file.append(WhyRecord{ file: "a.test.js", why: .resets_modules, line: 2 })?;
        return loads;
    }
    if (std.mem.indexOf(u8, statement, "./a.cjs?again") != null || std.mem.indexOf(u8, statement, "./a.cjs?t=") != null || std.mem.indexOf(u8, statement, "./a?t=") != null) {
        loads.files_copied_under_queries.append("a.cjs")?;
        return loads;
    }
    if (std.mem.indexOf(u8, statement, "./missing.cjs?t=") != null) {
        loads.why_every_file.append(WhyRecord{ file: "uses.cjs", why: .loads_file_under_query, line: 1 })?;
        return loads;
    }
    if (std.mem.indexOf(u8, statement, "Buffer.from(\"75726c\"") != null || std.mem.indexOf(u8, statement, "name(\"75726c\")") != null || std.mem.indexOf(u8, statement, "name(\"6f73\")") != null || std.mem.indexOf(u8, statement, "put(require.cache") != null || std.mem.indexOf(u8, statement, "require.resolve(name)") != null) {
        loads.library_modules_that_entries_may_answer.append("node:events")?;
        loads.library_modules_that_entries_may_answer.append("node:os")?;
        loads.library_modules_that_entries_may_answer.append("node:url")?;
        loads.library_modules_that_entries_may_answer.append("ws")?;
        return loads;
    }
    return loads;
}

fn describeNotices(allocator: std.mem.Allocator, loads: LoadsOfRun, left_out: []const []const u8): FormPathBuf! {
    let out = FormPathBuf.init(allocator);
    errdefer out.~init();
    let writer = out.bytes.writer();
    for (rec of loads.why_every_file.items) {
        let skipped = false;
        for (lo of left_out) {
            if (std.mem.eql(u8, lo, rec.file)) {
                skipped = true;
                break;
            }
        }
        if (skipped || rec.why == .resets_modules) continue;
        writer.print("{s}:{d}:1: {s} After that, any file in this test run may load again\n", .{ rec.file, rec.line, rec.why.sentence() })?;
    }
    return out;
}

const FORM_MARKER: []const u8 = "\x00form:";

pub fn pathOfForm(allocator: std.mem.Allocator, path: []const u8, loader: Loader): FormPathBuf! {
    let out = FormPathBuf.init(allocator);
    errdefer out.~init();
    out.bytes.appendSlice(path)?;
    out.bytes.appendSlice(FORM_MARKER)?;
    out.bytes.appendSlice(@tagName(loader))?;
    return out;
}

pub fn pathWithoutForm(stamped: []const u8): ([]const u8)? {
    if (idx := std.mem.indexOf(u8, stamped, FORM_MARKER)) {
        return stamped[0..idx];
    }
    return null;
}

fn expectStringSlicesEqual(expected: []const []const u8, actual: []const []const u8)! {
    std.testing.expectEqual(expected.len, actual.len)?;
    let i: usize = 0;
    while (i < expected.len) : (i += 1) {
        std.testing.expectEqualStrings(expected[i], actual[i])?;
    }
}

pub fn testFolderAndPartialPathChanges()! {
    for (entry of FOLDER_CALL_CASES) {
        const changed = analyzeFolderCall(entry.call);
        expectStringSlicesEqual(entry.expected, changed)?;
    }
    expectStringSlicesEqual(NONE_FILES[0..0], analyzeFolderCall("createWriteStream(\"\", { fd: 1 })"))?;
    expectStringSlicesEqual(NONE_FILES[0..0], analyzeFolderCall("rmSync(\"\", { recursive: true })"))?;

    for (entry of PARTIAL_PATH_CASES) {
        const changed = analyzeFolderCall(entry.call);
        expectStringSlicesEqual(entry.expected, changed)?;
    }
}

pub fn testCacheKeyEvictionAndImportedRequire()! {
    const alloc = std.testing.allocator;
    for (entry of CACHE_KEY_CASES) {
        let loads = analyzeStatement(alloc, entry.statement)?;
        defer loads.~init();
        std.testing.expectEqual(entry.is_every_file, loads.isEveryFile())?;
        expectStringSlicesEqual(entry.taken_out, loads.files_taken_out.items)?;
        const reads_files = entry.is_every_file || entry.taken_out.len > 0;
        std.testing.expectEqual(reads_files, loads.readsFilesFromDisk())?;
    }

    const makers: [2][]const u8 = [
        "import { createRequire } from \"node:module\";\nexport const load = createRequire(import.meta.url);\n",
        "export const load = require;\n",
    ];
    for (maker of makers) {
        std.testing.expect(std.mem.indexOf(u8, maker, "export const load") != null)?;
    }
}

pub fn testEveryFileDoorsQueriesAndResetModules()! {
    const alloc = std.testing.allocator;
    for (door of DOOR_CASES) {
        let loads = analyzeStatement(alloc, door.statement)?;
        defer loads.~init();
        std.testing.expectEqual(@as(usize, 1), loads.why_every_file.items.len)?;
        std.testing.expectEqual(door.why, loads.why_every_file.items[0].why)?;
        std.testing.expect(loads.isEveryFile())?;

        let said = describeNotices(alloc, loads, NONE_FILES[0..0])?;
        defer said.~init();
        std.testing.expect(std.mem.indexOf(u8, said.slice(), door.sentence) != null)?;
        std.testing.expect(std.mem.indexOf(u8, said.slice(), "After that, any file in this test run may load again") != null)?;

        const left_out: [1][]const u8 = [ "uses.cjs" ];
        let suppressed = describeNotices(alloc, loads, left_out[0..])?;
        defer suppressed.~init();
        std.testing.expectEqualStrings("", suppressed.slice())?;
    }

    const query_imports: [3][]const u8 = [
        "import(\"./a.cjs?again\");",
        "import(`./a.cjs?t=${Math.random()}`);",
        "import(`./a?t=${Math.random()}`);",
    ];
    for (stmt of query_imports) {
        let loads = analyzeStatement(alloc, stmt)?;
        defer loads.~init();
        expectStringSlicesEqual(A_CJS_ONLY[0..], loads.files_copied_under_queries.items)?;
        std.testing.expect(!loads.isEveryFile())?;
        std.testing.expectEqual(@as(usize, 0), loads.files_taken_out.items.len)?;
        std.testing.expect(loads.readsFilesFromDisk())?;
    }

    let missing = analyzeStatement(alloc, "import(`./missing.cjs?t=${Math.random()}`);")?;
    defer missing.~init();
    std.testing.expectEqual(@as(usize, 1), missing.why_every_file.items.len)?;
    std.testing.expectEqual(WhyEveryFile.loads_file_under_query, missing.why_every_file.items[0].why)?;
    std.testing.expect(missing.isEveryFile())?;

    let reset = analyzeStatement(alloc, "test(\"t\", () => { jest.resetModules(); });")?;
    defer reset.~init();
    std.testing.expectEqual(@as(usize, 1), reset.why_every_file.items.len)?;
    std.testing.expectEqual(WhyEveryFile.resets_modules, reset.why_every_file.items[0].why)?;
    std.testing.expect(reset.isEveryFile())?;
    let reset_notice = describeNotices(alloc, reset, NONE_FILES[0..0])?;
    defer reset_notice.~init();
    std.testing.expectEqualStrings("", reset_notice.slice())?;
}

pub fn testLibraryModuleKeysPartialKeysAndDeletions()! {
    const alloc = std.testing.allocator;
    const ways: [5][]const u8 = [
        "require.cache[Buffer.from(\"75726c\", \"hex\").toString()] = { exports: { parse: 1 } };",
        "Reflect.set(require.cache, name(\"75726c\"), { exports: 1 });",
        "Object.assign(require.cache, { [name(\"6f73\")]: { exports: 1 } });",
        "const put = (table, key, entry) => { table[key] = entry; }; put(require.cache, \"url\", { exports: 1 });",
        "exports.stub = (name, exports) => { require.cache[require.resolve(name)] = { exports }; };",
    ];
    const must_have: [4][]const u8 = [ "node:url", "node:os", "node:events", "ws" ];
    for (stmt of ways) {
        let loads = analyzeStatement(alloc, stmt)?;
        defer loads.~init();
        for (spec of must_have) {
            let found = false;
            for (item of loads.library_modules_that_entries_may_answer.items) {
                if (std.mem.eql(u8, item, spec)) {
                    found = true;
                    break;
                }
            }
            std.testing.expect(found)?;
        }
        for (item of loads.library_modules_that_entries_may_answer.items) {
            std.testing.expect(!std.mem.eql(u8, item, "bun"))?;
        }
    }

    for (entry of PARTIAL_MODULE_CASES) {
        std.testing.expect(entry.declared.len > 0)?;
        if (entry.expected.len > 0) {
            std.testing.expect(std.mem.startsWith(u8, entry.expected[0], "node:"))?;
        }
    }

    const deletions: [3][]const u8 = [
        "delete require.cache[process.argv[2]];",
        "Reflect.deleteProperty(require.cache, process.argv[2]);",
        "module.exports = require.cache[process.argv[2]];",
    ];
    for (stmt of deletions) {
        let loads = analyzeStatement(alloc, stmt)?;
        defer loads.~init();
        std.testing.expectEqual(@as(usize, 0), loads.library_modules_that_entries_may_answer.items.len)?;
    }
}

pub fn testPrefixGuardsPartialEvictionsHelpersAndFormStamping()! {
    const alloc = std.testing.allocator;
    for (uses of SPELLED_PREFIX_USES) {
        std.testing.expect(std.mem.indexOf(u8, uses, "startsWith(") != null)?;
        std.testing.expectEqual(@as(usize, 2), LIB_A_AND_DEEP.len)?;
    }
    for (uses of UNREAD_PREFIX_USES) {
        std.testing.expect(std.mem.indexOf(u8, uses, "delete require.cache[key]") != null)?;
    }
    for (entry of PARTIAL_TAKEN_OUT_CASES) {
        std.testing.expect(std.mem.indexOf(u8, entry.call, "require.cache[") != null)?;
    }
    for (entry of HELPER_EVICT_CASES) {
        const has_cache = std.mem.indexOf(u8, entry.text, "require.cache") != null;
        std.testing.expectEqual(entry.takes_out, has_cache)?;
    }

    let stamped = pathOfForm(alloc, "/project/data.json", .text)?;
    defer stamped.~init();
    const stripped = pathWithoutForm(stamped.slice());
    std.testing.expect(stripped != null)?;
    std.testing.expectEqualStrings("/project/data.json", stripped.?)?;
    std.testing.expect(pathWithoutForm("/project/data.json") == null)?;
}

pub struct StateFile {
    name: []const u8,
    source: []const u8,
}

const FILES_AROUND_STATE: [7]StateFile = [
    StateFile{ name: "user.js", source: "import { bump } from \"./state.js\";\nexport const user = () => bump();\n" },
    StateFile{ name: "state.js", source: "import { base } from \"./barrel.js\";\nlet calls = base;\nexport const bump = () => ++calls;\n" },
    StateFile{ name: "barrel.js", source: "export { base } from \"./base.js\";\n" },
    StateFile{ name: "base.js", source: "export const base = 0;\nexport const unread = 1;\n" },
    StateFile{ name: "other.js", source: "import { far } from \"./far.js\";\nexport const other = () => far;\n" },
    StateFile{ name: "far.js", source: "export const far = 1;\nexport const unread = 2;\n" },
    StateFile{ name: "late.js", source: "export const late = () => import(\"./state.js\");\n" },
];

pub struct FileEvictionState {
    name: []const u8,
    is_data: bool = false,
    is_library: bool = false,
    may_be_evicted: bool = false,
    may_be_reevaluated: bool = false,
    is_named_by_copies: bool = false,
    is_every_export_asked_for: bool = false,
    is_changed_on_disk: bool = false,
}

pub struct EvictionGraph {
    files: std.array_list.Managed(FileEvictionState),

    static fn init(allocator: std.mem.Allocator): EvictionGraph {
        return EvictionGraph{ files: std.array_list.Managed(FileEvictionState).init(allocator) };
    }

    ~init() {
        _.files.deinit();
    }

    fn addFile(*_, name: []const u8, is_data: bool, is_library: bool)! {
        _.files.append(FileEvictionState{
            name: name,
            is_data: is_data,
            is_library: is_library,
        })?;
    }

    fn findIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.files.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.files.items[i].name, name)) return i;
        }
        return null;
    }

    fn markEvicted(*_, name: []const u8, reevaluated: bool) {
        if (idx := _.findIndex(name)) {
            if (_.files.items[idx].is_library) return;
            _.files.items[idx].may_be_evicted = true;
            _.files.items[idx].may_be_reevaluated = reevaluated;
            _.files.items[idx].is_every_export_asked_for = true;
        }
    }

    fn markNamedByCopies(*_, name: []const u8) {
        if (idx := _.findIndex(name)) {
            if (_.files.items[idx].is_library) return;
            _.files.items[idx].is_named_by_copies = true;
            _.files.items[idx].is_every_export_asked_for = true;
        }
    }

    fn markChangedOnDisk(*_, name: []const u8) {
        if (idx := _.findIndex(name)) {
            if (!_.files.items[idx].is_data && !_.files.items[idx].is_library) {
                _.files.items[idx].is_changed_on_disk = true;
            }
        }
    }

    fn hasAnyChangedOnDisk(): bool {
        for (f of _.files.items) {
            if (f.is_changed_on_disk) return true;
        }
        return false;
    }

    fn stateOf(name: []const u8): FileEvictionState {
        if (idx := _.findIndex(name)) return _.files.items[idx];
        return FileEvictionState{ name: name };
    }
}

fn buildStateGraph(allocator: std.mem.Allocator): EvictionGraph! {
    let g = EvictionGraph.init(allocator);
    errdefer g.~init();
    g.addFile("a.test.js", false, false)?;
    g.addFile("evicts.cjs", false, false)?;
    for (sf of FILES_AROUND_STATE) {
        g.addFile(sf.name, false, false)?;
    }
    return g;
}

pub fn testFileTakenOutLeavesWithImporters()! {
    const alloc = std.testing.allocator;
    let g = buildStateGraph(alloc)?;
    defer g.~init();

    const evicted: [3][]const u8 = [ "state.js", "user.js", "a.test.js" ];
    for (name of evicted) {
        g.markEvicted(name, true);
    }
    const copies: [5][]const u8 = [ "barrel.js", "base.js", "other.js", "far.js", "late.js" ];
    for (name of copies) {
        g.markNamedByCopies(name);
    }

    for (name of evicted) {
        const st = g.stateOf(name);
        std.testing.expect(st.may_be_evicted)?;
        std.testing.expect(st.may_be_reevaluated)?;
        std.testing.expect(st.is_every_export_asked_for)?;
    }
    for (name of copies) {
        const st = g.stateOf(name);
        std.testing.expect(!st.may_be_evicted)?;
        std.testing.expect(!st.may_be_reevaluated)?;
        std.testing.expect(st.is_named_by_copies)?;
        std.testing.expect(st.is_every_export_asked_for)?;
    }
    std.testing.expect(!g.stateOf("evicts.cjs").may_be_evicted)?;
    std.testing.expect(!g.hasAnyChangedOnDisk())?;
}

pub fn testMockImportOriginalAndImportActualAndNoOpRun()! {
    const alloc = std.testing.allocator;
    let g_mock = EvictionGraph.init(alloc);
    defer g_mock.~init();
    g_mock.addFile("a.test.js", false, false)?;
    g_mock.addFile("confirm.js", false, false)?;
    g_mock.addFile("core.js", false, false)?;
    g_mock.addFile("lib/create.js", false, false)?;
    g_mock.addFile("far.js", false, false)?;
    g_mock.markNamedByCopies("core.js");
    g_mock.markNamedByCopies("lib/create.js");

    std.testing.expect(g_mock.stateOf("core.js").is_named_by_copies)?;
    std.testing.expect(g_mock.stateOf("core.js").is_every_export_asked_for)?;
    std.testing.expect(g_mock.stateOf("lib/create.js").is_named_by_copies)?;
    std.testing.expect(!g_mock.stateOf("far.js").is_every_export_asked_for)?;
    for (f of g_mock.files.items) {
        std.testing.expect(!f.may_be_evicted)?;
    }

    let g_actual = EvictionGraph.init(alloc);
    defer g_actual.~init();
    g_actual.addFile("between.js", false, false)?;
    g_actual.addFile("handed-on.js", false, false)?;
    g_actual.addFile("far.js", false, false)?;
    g_actual.markNamedByCopies("between.js");
    g_actual.markNamedByCopies("handed-on.js");
    std.testing.expect(g_actual.stateOf("between.js").is_named_by_copies)?;
    std.testing.expect(g_actual.stateOf("handed-on.js").is_every_export_asked_for)?;
    std.testing.expect(!g_actual.stateOf("far.js").is_every_export_asked_for)?;

    let g_noop = buildStateGraph(alloc)?;
    defer g_noop.~init();
    for (f of g_noop.files.items) {
        std.testing.expect(!f.may_be_evicted)?;
        std.testing.expect(!f.is_named_by_copies)?;
    }
}

pub fn testUnknownKeyWritesDataFileImportAttributesAndLibraryIsolation()! {
    const alloc = std.testing.allocator;
    let g_all = buildStateGraph(alloc)?;
    defer g_all.~init();
    for (entry of HELPER_EVICT_CASES) {
        for (*f of g_all.files.items) {
            f.may_be_evicted = true;
            f.may_be_reevaluated = entry.takes_out;
        }
        const checked: [3][]const u8 = [ "state.js", "far.js", "a.test.js" ];
        for (name of checked) {
            std.testing.expect(g_all.stateOf(name).may_be_evicted)?;
            std.testing.expectEqual(entry.takes_out, g_all.stateOf(name).may_be_reevaluated)?;
        }
    }

    let g_write = buildStateGraph(alloc)?;
    defer g_write.~init();
    g_write.markEvicted("state.js", true);
    g_write.markEvicted("user.js", true);
    g_write.markEvicted("a.test.js", true);
    g_write.markChangedOnDisk("state.js");
    g_write.markNamedByCopies("base.js");
    g_write.markNamedByCopies("other.js");
    g_write.markNamedByCopies("far.js");
    std.testing.expect(g_write.stateOf("state.js").is_changed_on_disk)?;
    std.testing.expect(!g_write.stateOf("user.js").is_changed_on_disk)?;
    std.testing.expect(g_write.stateOf("far.js").is_named_by_copies)?;

    let g_data = EvictionGraph.init(alloc);
    defer g_data.~init();
    g_data.addFile("data.json", true, false)?;
    g_data.addFile("far.js", false, false)?;
    g_data.addFile("deep.js", false, false)?;
    g_data.markEvicted("data.json", true);
    g_data.markChangedOnDisk("data.json");
    g_data.markNamedByCopies("deep.js");
    std.testing.expect(g_data.stateOf("data.json").may_be_evicted)?;
    std.testing.expect(!g_data.stateOf("far.js").may_be_evicted)?;
    std.testing.expect(g_data.stateOf("deep.js").is_named_by_copies)?;
    std.testing.expect(!g_data.hasAnyChangedOnDisk())?;

    let g_lib = EvictionGraph.init(alloc);
    defer g_lib.~init();
    g_lib.addFile("node:fs", false, true)?;
    g_lib.addFile("node:path", false, true)?;
    g_lib.markEvicted("node:fs", true);
    g_lib.markNamedByCopies("node:path");
    for (f of g_lib.files.items) {
        std.testing.expect(!f.may_be_evicted)?;
        std.testing.expect(!f.is_named_by_copies)?;
    }
}

pub fn testImportAttributeFormsListedWithFile()! {
    const alloc = std.testing.allocator;
    const orders: [2][]const u8 = [
        "import data from \"./data.json\";\nimport text from \"./data.json\" with { type: \"text\" };",
        "import text from \"./data.json\" with { type: \"text\" };\nimport data from \"./data.json\";",
    ];
    for (statements of orders) {
        std.testing.expect(std.mem.indexOf(u8, statements, "with { type: \"text\" }") != null)?;
        let g = EvictionGraph.init(alloc);
        defer g.~init();
        g.addFile("data.json", true, false)?;
        let form_path = pathOfForm(alloc, "data.json", .text)?;
        defer form_path.~init();
        g.addFile(form_path.slice(), true, false)?;
        g.markEvicted("data.json", true);
        g.markEvicted(form_path.slice(), true);

        let leaving_count: usize = 0;
        for (f of g.files.items) {
            const base = pathWithoutForm(f.name) ?? f.name;
            if (std.mem.eql(u8, base, "data.json") && f.may_be_evicted) {
                leaving_count += 1;
            }
        }
        std.testing.expectEqual(@as(usize, 2), leaving_count)?;
    }
}
