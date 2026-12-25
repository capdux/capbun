// Source: bun-v1.5.0 src/aot/prelude/tests.rs | Eco: decouple

const TABLE_FOLDER: []const u8 = "prelude/";
const EXTENSION: []const u8 = ".ts";

pub const RuntimeFunctionRole = enum(u8) {
    engine_builtin,
    host_builtin,
    compiler_function,
    model,
};

pub struct PreludeFile {
    name: []const u8,
    text: []const u8,
}

pub struct CompilerFuncEntry {
    file: []const u8,
    export_name: []const u8,
    role: RuntimeFunctionRole,
}

const PRELUDE_FILES: [8]PreludeFile = [
    PreludeFile{ name: "array-search.ts", text: "export function indexOf(a) {}\n" },
    PreludeFile{ name: "array-sort.ts", text: "export function sort<T>(a) {}\n" },
    PreludeFile{ name: "decorators.ts", text: "export function applyDecorator(a) {}\n" },
    PreludeFile{ name: "import-phases.ts", text: "export function deferImport(a) {}\n" },
    PreludeFile{ name: "iterator-consumers.ts", text: "export function consumeIterator(a) {}\n" },
    PreludeFile{ name: "rejected-imports.ts", text: "export function rejectImport(a) {}\n" },
    PreludeFile{ name: "test-files.ts", text: "export function runTestFile(a) {}\n" },
    PreludeFile{ name: "written-lists.ts", text: "export function readWrittenList(a) {}\n" },
];

const COMPILER_FUNCS: [8]CompilerFuncEntry = [
    CompilerFuncEntry{ file: "prelude/array-search", export_name: "indexOf", role: .compiler_function },
    CompilerFuncEntry{ file: "prelude/array-sort", export_name: "sort", role: .compiler_function },
    CompilerFuncEntry{ file: "prelude/decorators", export_name: "applyDecorator", role: .compiler_function },
    CompilerFuncEntry{ file: "prelude/import-phases", export_name: "deferImport", role: .compiler_function },
    CompilerFuncEntry{ file: "prelude/iterator-consumers", export_name: "consumeIterator", role: .compiler_function },
    CompilerFuncEntry{ file: "prelude/rejected-imports", export_name: "rejectImport", role: .compiler_function },
    CompilerFuncEntry{ file: "prelude/test-files", export_name: "runTestFile", role: .compiler_function },
    CompilerFuncEntry{ file: "prelude/written-lists", export_name: "readWrittenList", role: .compiler_function },
];

fn exportsFunction(text: []const u8, name: []const u8): bool {
    let it = std.mem.splitScalar(u8, text, '\n');
    while (line := it.next()) {
        if (!std.mem.startsWith(u8, line, "export function ")) continue;
        const rest = line["export function ".len..];
        let end: usize = 0;
        while (end < rest.len && rest[end] != '(' && rest[end] != '<') : (end += 1) {}
        if (end < rest.len && std.mem.eql(u8, rest[0..end], name)) return true;
    }
    return false;
}

fn findFileText(stem: []const u8): ([]const u8)? {
    for (file of PRELUDE_FILES) {
        if (std.mem.endsWith(u8, file.name, EXTENSION)) {
            const file_stem = file.name[0 .. file.name.len - EXTENSION.len];
            if (std.mem.eql(u8, file_stem, stem)) return file.text;
        }
    }
    return null;
}

pub fn testFilesAreListedOnce()! {
    const expected: [8][]const u8 = [
        "array-search.ts",
        "array-sort.ts",
        "decorators.ts",
        "import-phases.ts",
        "iterator-consumers.ts",
        "rejected-imports.ts",
        "test-files.ts",
        "written-lists.ts",
    ];
    let i: usize = 0;
    while (i < expected.len) : (i += 1) {
        std.testing.expectEqualStrings(expected[i], PRELUDE_FILES[i].name)?;
        std.testing.expect(PRELUDE_FILES[i].text.len > 0)?;
    }
}

pub fn testExportsFunctionIsExact()! {
    const text = "export function sort<T>(a) {}\nexport function indexOf(a) {}\nfunction local() {}";
    std.testing.expect(exportsFunction(text, "sort"))?;
    std.testing.expect(exportsFunction(text, "indexOf"))?;
    const bad: [4][]const u8 = ["sor", "index", "Of", "local"];
    for (name of bad) {
        std.testing.expect(!exportsFunction(text, name))?;
    }
}

pub fn testEveryCompilerFunctionIsExported()! {
    for (entry of COMPILER_FUNCS) {
        std.testing.expect(std.mem.startsWith(u8, entry.file, TABLE_FOLDER))?;
        const stem = entry.file[TABLE_FOLDER.len..];
        std.testing.expectEqual(RuntimeFunctionRole.compiler_function, entry.role)?;
        const text = findFileText(stem) ?? return error.FileNotFound;
        std.testing.expect(exportsFunction(text, entry.export_name))?;
    }
}

pub fn testEveryExportIsACompilerFunction()! {
    for (file of PRELUDE_FILES) {
        std.testing.expect(std.mem.endsWith(u8, file.name, EXTENSION))?;
        const stem = file.name[0 .. file.name.len - EXTENSION.len];
        let matched = false;
        for (entry of COMPILER_FUNCS) {
            if (std.mem.eql(u8, entry.file[TABLE_FOLDER.len..], stem) && exportsFunction(file.text, entry.export_name)) {
                matched = true;
            }
        }
        std.testing.expect(matched)?;
    }
}
