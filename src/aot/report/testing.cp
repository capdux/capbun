// Source: bun-v1.5.0 src/aot/report/testing.rs | Eco: decouple

import ids from "../ir/ids.cp";

pub const ModuleId = ids.ModuleId;
pub const FunctionId = ids.FunctionId;
pub const ABSENT_WORD: u32 = ids.ABSENT_WORD;

pub const PROGRAM: u32 = 0;
pub const DEPENDENCY: u32 = 1;
pub const RUNTIME: u32 = 2;
pub const LINE_1_COLUMN_5: u32 = 4;
pub const LINE_2_COLUMN_14: u32 = 28;
pub const BODY_OF_PROGRAM: u32 = 2;

const PROGRAM_PATH: []const u8 = "src/a.ts";
const PROGRAM_TEXT: []const u8 = "let first = 1;\nlet second = first.size;\nexport {};\n";
const DEPENDENCY_PATH: []const u8 = "node_modules/b/b.js";
const DEPENDENCY_TEXT: []const u8 = "module.exports = {};\n";
const RUNTIME_PATH: []const u8 = "node:fs";

pub enum ModuleOrigin: u8 {
    Program,
    Dependency,
    Runtime,
}

pub struct SourceLocation {
    module: u32,
    position: u32,
}

pub const NO_LOCATION: SourceLocation = SourceLocation{
    module: ABSENT_WORD,
    position: 0,
};

pub struct Position {
    module: ModuleId,
    offset: u32,
}

pub struct Witness {
    function: u32,
    value: u32,
    location: SourceLocation,
}

pub struct TextRange {
    offset: u32,
    length: u32,
}

pub struct FunctionNameRecord {
    function: u32,
    module: u32,
    name: TextRange,
}

pub struct LayoutNameRecord {
    layout: u32,
    name: TextRange,
}

pub struct ModuleSourceEntry {
    path: []const u8,
    text: []const u8,
    origin: ModuleOrigin,
    package_name: ([]const u8)?,
}

pub struct MarkedText {
    text: std.array_list.Managed(u8),
    places: std.array_list.Managed(u32),

    static fn init(allocator: std.mem.Allocator): MarkedText {
        return MarkedText{
            text: std.array_list.Managed(u8).init(allocator),
            places: std.array_list.Managed(u32).init(allocator),
        };
    }

    ~init() {
        _.text.deinit();
        _.places.deinit();
    }
}

pub struct FunctionSpec {
    function: u32,
    module: u32,
    name: []const u8,
}

pub struct LayoutSpec {
    layout: u32,
    name: []const u8,
}

const FUNCTIONS: [3]FunctionSpec = [
    FunctionSpec{ function: 0, module: PROGRAM, name: "double" },
    FunctionSpec{ function: 1, module: RUNTIME, name: "readFile" },
    FunctionSpec{ function: BODY_OF_PROGRAM, module: PROGRAM, name: "" },
];

const LAYOUTS: [2]LayoutSpec = [
    LayoutSpec{ layout: 0, name: "Item" },
    LayoutSpec{ layout: 1, name: "Order" },
];

pub fn location(module: u32, position: u32): SourceLocation {
    return SourceLocation{ module: module, position: position };
}

pub fn at(module: u32, offset: u32): Position? {
    return Position{
        module: ModuleId{ raw: module },
        offset: offset,
    };
}

pub fn witness(function: u32, loc: SourceLocation): Witness {
    return Witness{
        function: function,
        value: ABSENT_WORD,
        location: loc,
    };
}

pub fn textAndPlaces(allocator: std.mem.Allocator, marked: []const u8): MarkedText! {
    let out = MarkedText.init(allocator);
    for (ch of marked) {
        if (ch == '$' || ch == '^') {
            out.places.append(@as(u32, @intCast(out.text.items.len)))?;
        }
        if (ch != '^') {
            out.text.append(ch)?;
        }
    }
    return move out;
}

pub fn appendName(text: *std.array_list.Managed(u8), name: []const u8): TextRange! {
    const offset = @as(u32, @intCast(text.items.len));
    text.appendSlice(name)?;
    const length = @as(u32, @intCast(name.len));
    return TextRange{ offset: offset, length: length };
}

pub struct FixtureData {
    sources: [3]ModuleSourceEntry,
    text_buf: std.array_list.Managed(u8),
    function_names: [3]FunctionNameRecord,
    layout_names: [2]LayoutNameRecord,
    thread_count: u32,

    static fn init(allocator: std.mem.Allocator): FixtureData! {
        let text_buf = std.array_list.Managed(u8).init(allocator);
        errdefer text_buf.deinit();
        let fn_recs: [3]FunctionNameRecord = undefined;
        let i: usize = 0;
        while (i < FUNCTIONS.len) : (i += 1) {
            const spec = FUNCTIONS[i];
            const range = appendName(&text_buf, spec.name)?;
            fn_recs[i] = FunctionNameRecord{
                function: spec.function,
                module: spec.module,
                name: range,
            };
        }
        let ly_recs: [2]LayoutNameRecord = undefined;
        let j: usize = 0;
        while (j < LAYOUTS.len) : (j += 1) {
            const spec = LAYOUTS[j];
            const range = appendName(&text_buf, spec.name)?;
            ly_recs[j] = LayoutNameRecord{
                layout: spec.layout,
                name: range,
            };
        }
        return FixtureData{
            sources: [
                ModuleSourceEntry{ path: PROGRAM_PATH, text: PROGRAM_TEXT, origin: .Program, package_name: null },
                ModuleSourceEntry{ path: DEPENDENCY_PATH, text: DEPENDENCY_TEXT, origin: .Dependency, package_name: "b" },
                ModuleSourceEntry{ path: RUNTIME_PATH, text: "", origin: .Runtime, package_name: null },
            ],
            text_buf: move text_buf,
            function_names: fn_recs,
            layout_names: ly_recs,
            thread_count: 1,
        };
    }

    ~init() {
        _.text_buf.deinit();
    }
}

pub fn testReportTestingHelpers(allocator: std.mem.Allocator)! {
    const loc = location(PROGRAM, LINE_1_COLUMN_5);
    std.testing.expectEqual(PROGRAM, loc.module)?;
    std.testing.expectEqual(LINE_1_COLUMN_5, loc.position)?;
    const pos = at(DEPENDENCY, LINE_2_COLUMN_14);
    std.testing.expect(pos != null)?;
    std.testing.expectEqual(DEPENDENCY, pos.?.module.raw)?;
    const wit = witness(BODY_OF_PROGRAM, NO_LOCATION);
    std.testing.expectEqual(ABSENT_WORD, wit.value)?;
    const marked = textAndPlaces(allocator, "let ^a = $b;")?;
    std.testing.expectEqualStrings("let a = $b;", marked.text.items)?;
    std.testing.expectEqual(@as(usize, 2), marked.places.items.len)?;
    const fixture = FixtureData.init(allocator)?;
    std.testing.expectEqual(@as(u32, 1), fixture.thread_count)?;
    std.testing.expectEqual(@as(usize, 3), fixture.function_names.len)?;
    std.testing.expectEqual(@as(usize, 2), fixture.layout_names.len)?;
}
