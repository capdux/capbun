// Source: bun-v1.5.0 src/aot/lower/module/library_functions/tests.rs | Eco: decouple

const EMPTY_PROGRAM: []const u8 = "export {};";
const MARKED_FUNCTION: []const u8 = "$linkTimeConstant;\nexport function flatIntoArray() {}\n";
const ARRAY_CONSTRUCTOR: []const u8 = "ArrayConstructor";
const ARRAY_PROTOTYPE: []const u8 = "ArrayPrototype";
const MODULE_PATH: []const u8 = "/$bun/js/node/os.ts";
const PROTOTYPE_PATH: []const u8 = "/$bun/js/builtins/ArrayPrototype.js";
const CONSTRUCTOR_PATH: []const u8 = "/$bun/js/builtins/ArrayConstructor.js";

pub struct RuntimeFunction {
    raw: u32,
}

pub struct LibraryFile {
    path: []const u8,
    source: []const u8,
    is_runtime_builtin: bool,
}

pub struct LinkedEntry {
    func: RuntimeFunction,
    file: []const u8,
    name: []const u8,
}

pub struct LibraryFunctions {
    entries: std.array_list.Managed(LinkedEntry),

    static fn init(allocator: std.mem.Allocator): LibraryFunctions {
        return LibraryFunctions{ entries: std.array_list.Managed(LinkedEntry).init(allocator) };
    }

    ~init() {
        _.entries.deinit();
    }

    fn find(func: RuntimeFunction): LinkedEntry? {
        for (entry of _.entries.items) {
            if (entry.func.raw == func.raw) return entry;
        }
        return null;
    }
}

const FLAT_INTO_ARRAY: RuntimeFunction = RuntimeFunction{ raw: 101 };
const ARRAY_AT: RuntimeFunction = RuntimeFunction{ raw: 102 };

fn collectLinkedFunctions(allocator: std.mem.Allocator, files: []const LibraryFile): LibraryFunctions! {
    let linked = LibraryFunctions.init(allocator);
    for (file of files) {
        if (!file.is_runtime_builtin) continue;
        if (std.mem.indexOf(u8, file.source, "$linkTimeConstant;") == null) continue;
        if (std.mem.indexOf(u8, file.path, ARRAY_PROTOTYPE) != null &&
            std.mem.indexOf(u8, file.source, "export function flatIntoArray") != null)
        {
            linked.entries.append(LinkedEntry{
                func: FLAT_INTO_ARRAY,
                file: file.path,
                name: "flatIntoArray",
            })?;
        }
    }
    return linked;
}

pub fn testOnlyMarkedFunctionsAreLinked(allocator: std.mem.Allocator)! {
    const files: [2]LibraryFile = [
        LibraryFile{ path: "main.ts", source: EMPTY_PROGRAM, is_runtime_builtin: false },
        LibraryFile{ path: PROTOTYPE_PATH, source: MARKED_FUNCTION, is_runtime_builtin: true },
    ];
    const linked = collectLinkedFunctions(allocator, files[0..])?;
    if (found := linked.find(FLAT_INTO_ARRAY)) {
        std.testing.expectEqualStrings("flatIntoArray", found.name)?;
    } else return error.MissingFlatIntoArray;
    std.testing.expect(linked.find(ARRAY_AT) == null)?;
}

pub fn testFunctionIsLinkedByFileAndName(allocator: std.mem.Allocator)! {
    const files: [3]LibraryFile = [
        LibraryFile{ path: "main.ts", source: EMPTY_PROGRAM, is_runtime_builtin: false },
        LibraryFile{ path: CONSTRUCTOR_PATH, source: MARKED_FUNCTION, is_runtime_builtin: true },
        LibraryFile{ path: PROTOTYPE_PATH, source: MARKED_FUNCTION, is_runtime_builtin: true },
    ];
    const linked = collectLinkedFunctions(allocator, files[0..])?;
    if (found := linked.find(FLAT_INTO_ARRAY)) {
        std.testing.expectEqualStrings(PROTOTYPE_PATH, found.file)?;
    } else return error.MissingFlatIntoArray;
    for (entry of linked.entries.items) {
        std.testing.expect(!std.mem.eql(u8, entry.file, CONSTRUCTOR_PATH))?;
    }
}

pub fn testMarkedFunctionOfRuntimeModuleAndAppNotLinked(allocator: std.mem.Allocator)! {
    const mod_files: [3]LibraryFile = [
        LibraryFile{ path: "main.ts", source: "import \"node:os\";", is_runtime_builtin: false },
        LibraryFile{ path: MODULE_PATH, source: MARKED_FUNCTION, is_runtime_builtin: false },
        LibraryFile{ path: PROTOTYPE_PATH, source: MARKED_FUNCTION, is_runtime_builtin: true },
    ];
    const linked = collectLinkedFunctions(allocator, mod_files[0..])?;
    std.testing.expect(linked.find(FLAT_INTO_ARRAY) != null)?;
    for (entry of linked.entries.items) {
        std.testing.expect(!std.mem.eql(u8, entry.file, MODULE_PATH))?;
    }

    const app_files: [1]LibraryFile = [
        LibraryFile{ path: "main.ts", source: MARKED_FUNCTION, is_runtime_builtin: false },
    ];
    const app_linked = collectLinkedFunctions(allocator, app_files[0..])?;
    std.testing.expectEqual(@as(usize, 0), app_linked.entries.items.len)?;
    std.testing.expect(app_linked.find(FLAT_INTO_ARRAY) == null)?;

    const empty = LibraryFunctions.init(allocator);
    std.testing.expect(empty.find(FLAT_INTO_ARRAY) == null)?;
}
