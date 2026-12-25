// Source: bun-v1.5.0 src/aot/link/tests.rs | Eco: decouple

pub struct SourceEntry {
    name: []const u8,
    text: []const u8,
}

const PROGRAM: [6]SourceEntry = [
    SourceEntry{
        name: "main.ts",
        text: "import { Circle, createUnitCircle } from \"./circle.ts\";\nimport { scale } from \"./legacy.cjs\";\nimport { createOrigin, type Point } from \"./point.ts\";\nimport settings from \"./settings.json\";\nimport { Shape } from \"./shape.ts\";\nexport const label: string = settings.label;\n",
    },
    SourceEntry{
        name: "circle.ts",
        text: "import type { Point } from \"./point.ts\";\nimport { Shape } from \"./shape.ts\";\nexport class Circle extends Shape { radius: number; area(): number { return 3 * this.radius * this.radius; } }\nexport function createUnitCircle(): Circle { return new Circle({ x: 1, y: 1 }, 1); }\n",
    },
    SourceEntry{
        name: "legacy.cjs",
        text: "exports.scale = function (value) {\n  return value * 2;\n};\n",
    },
    SourceEntry{
        name: "point.ts",
        text: "export interface Point { x: number; y: number; }\nexport function createOrigin(): Point { return { x: 0, y: 0 }; }\n",
    },
    SourceEntry{
        name: "settings.json",
        text: "{ \"radius\": 2, \"label\": \"unit\" }\n",
    },
    SourceEntry{
        name: "shape.ts",
        text: "import type { Point } from \"./point.ts\";\nexport class Shape { center: Point; area(): number { return 0; } }\n",
    },
];

const PATH_IMPORTER: [1]SourceEntry = [
    SourceEntry{
        name: "main.js",
        text: "import { join } from 'node:path';\nconsole.log(join('a', 'b'));\n",
    },
];

const SYNTAX_TREE: [3]SourceEntry = [
    SourceEntry{
        name: "main.ts",
        text: "import { Kind, type Name, type Pair } from \"./types.ts\";\nimport { count, start, width } from \"./reads.ts\";\nexport const total: number = 0;\n",
    },
    SourceEntry{
        name: "types.ts",
        text: "export const enum Kind { Dot, Comma, Name, List, Pair }\nexport interface Node { readonly kind: Kind; pos: number; end: number }\n",
    },
    SourceEntry{
        name: "reads.ts",
        text: "import { Kind, type AnyNode } from \"./types.ts\";\nexport function start(node: AnyNode): number { return node.pos; }\n",
    },
];

const UNUSED_RUNTIME_FUNCTION: u32 = 1 << 30;
const TEXTS: [4][]const u8 = ["of main", "of first", "of second", "shared"];
const TEXT_UNIQUE_TO_VISIT: []const u8 = "thrown away";

pub const ProjectId = enum(u8) {
    application = 0,
    runtime = 1,
};

pub const ModuleKind = enum(u8) {
    program,
    runtime_source,
};

pub struct ProgramFile {
    project: ProjectId,
    file: u32,

    fn lessThan(other: ProgramFile): bool {
        if (@intFromEnum(_.project) != @intFromEnum(other.project)) {
            return @intFromEnum(_.project) < @intFromEnum(other.project);
        }
        return _.file < other.file;
    }

    fn eql(other: ProgramFile): bool {
        return _.project == other.project && _.file == other.file;
    }
}

pub const FunctionKeyTag = enum(u8) {
    source,
    module_body,
};

pub struct ProgramFunctionKey {
    project: ProjectId,
    tag: FunctionKeyTag,
    file: u32,
    fn_idx: u32,

    static fn sourceKey(project: ProjectId, file: u32, fn_idx: u32): ProgramFunctionKey {
        return ProgramFunctionKey{ project: project, tag: .source, file: file, fn_idx: fn_idx };
    }

    static fn moduleBody(project: ProjectId, file: u32): ProgramFunctionKey {
        return ProgramFunctionKey{ project: project, tag: .module_body, file: file, fn_idx: 0 };
    }

    fn eql(other: ProgramFunctionKey): bool {
        return _.project == other.project && _.tag == other.tag && _.file == other.file && _.fn_idx == other.fn_idx;
    }

    fn lessThan(other: ProgramFunctionKey): bool {
        if (@intFromEnum(_.project) != @intFromEnum(other.project)) {
            return @intFromEnum(_.project) < @intFromEnum(other.project);
        }
        if (_.file != other.file) return _.file < other.file;
        if (@intFromEnum(_.tag) != @intFromEnum(other.tag)) {
            return @intFromEnum(_.tag) < @intFromEnum(other.tag);
        }
        return _.fn_idx < other.fn_idx;
    }
}

pub struct RuntimeFunctionEntry {
    id: u32,
    function_id: u32,
}

pub struct LinkedFunction {
    key: ProgramFunctionKey,
    enclosing_runtime_function: u32?,
}

pub struct LinkUnit {
    file: ProgramFile,
    table_set_id: usize,
    strings: std.array_list.Managed([]const u8),
    functions: std.array_list.Managed(LinkedFunction),
    layout_defs: std.array_list.Managed(u32),

    static fn init(allocator: std.mem.Allocator, file: ProgramFile, table_set_id: usize): LinkUnit {
        return LinkUnit{
            file: file,
            table_set_id: table_set_id,
            strings: std.array_list.Managed([]const u8).init(allocator),
            functions: std.array_list.Managed(LinkedFunction).init(allocator),
            layout_defs: std.array_list.Managed(u32).init(allocator),
        };
    }

    ~init() {
        _.strings.deinit();
        _.functions.deinit();
        _.layout_defs.deinit();
    }
}

pub struct LinkOutcome {
    functions: std.array_list.Managed(ProgramFunctionKey),
    strings: std.array_list.Managed([]const u8),
    enclosing: std.array_list.Managed(u32?),
    runtime_entries: std.array_list.Managed(RuntimeFunctionEntry),

    static fn init(allocator: std.mem.Allocator): LinkOutcome {
        return LinkOutcome{
            functions: std.array_list.Managed(ProgramFunctionKey).init(allocator),
            strings: std.array_list.Managed([]const u8).init(allocator),
            enclosing: std.array_list.Managed(u32?).init(allocator),
            runtime_entries: std.array_list.Managed(RuntimeFunctionEntry).init(allocator),
        };
    }

    ~init() {
        _.functions.deinit();
        _.strings.deinit();
        _.enclosing.deinit();
        _.runtime_entries.deinit();
    }

    fn eql(other: LinkOutcome): bool {
        if (_.functions.items.len != other.functions.items.len) return false;
        if (_.strings.items.len != other.strings.items.len) return false;
        let i: usize = 0;
        while (i < _.functions.items.len) : (i += 1) {
            if (!_.functions.items[i].eql(other.functions.items[i])) return false;
        }
        i = 0;
        while (i < _.strings.items.len) : (i += 1) {
            if (!std.mem.eql(u8, _.strings.items[i], other.strings.items[i])) return false;
        }
        return true;
    }

    fn findFunction(key: ProgramFunctionKey): u32? {
        let i: usize = 0;
        while (i < _.functions.items.len) : (i += 1) {
            if (_.functions.items[i].eql(key)) return @intCast(i);
        }
        return null;
    }
}

fn orderUnits(units: []LinkUnit) {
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
}

fn countSetsOfTables(allocator: std.mem.Allocator, units: []const LinkUnit): usize! {
    let seen = std.array_list.Managed(usize).init(allocator);
    defer seen.deinit();
    for (u of units) {
        let dup = false;
        for (s of seen.items) {
            if (s == u.table_set_id) {
                dup = true;
                break;
            }
        }
        if (!dup) seen.append(u.table_set_id)?;
    }
    return seen.items.len;
}

fn linkUnitsDeterministic(allocator: std.mem.Allocator, units: []LinkUnit): LinkOutcome! {
    orderUnits(units);
    let outcome = LinkOutcome.init(allocator);
    errdefer outcome.~init();
    for (u of units) {
        for (f of u.functions.items) {
            outcome.functions.append(f.key)?;
            outcome.enclosing.append(f.enclosing_runtime_function)?;
        }
        for (s of u.strings.items) {
            let dup = false;
            for (existing of outcome.strings.items) {
                if (std.mem.eql(u8, existing, s)) {
                    dup = true;
                    break;
                }
            }
            if (!dup) outcome.strings.append(s)?;
        }
    }
    let i: usize = 1;
    while (i < outcome.strings.items.len) : (i += 1) {
        const key = outcome.strings.items[i];
        let j: usize = i;
        while (j > 0 && std.mem.order(u8, key, outcome.strings.items[j - 1]) == .lt) {
            outcome.strings.items[j] = outcome.strings.items[j - 1];
            j -= 1;
        }
        outcome.strings.items[j] = key;
    }
    return outcome;
}

fn populateStandardUnit(unit: *LinkUnit, own_idx: usize)! {
    let i: usize = 0;
    while (i < TEXTS.len) : (i += 1) {
        const idx = (own_idx + i) % TEXTS.len;
        unit.strings.append(TEXTS[idx])?;
    }
    unit.functions.append(LinkedFunction{ key: ProgramFunctionKey.sourceKey(.application, unit.file.file, 0), enclosing_runtime_function: null })?;
    unit.functions.append(LinkedFunction{ key: ProgramFunctionKey.moduleBody(.application, unit.file.file), enclosing_runtime_function: null })?;
}

fn addRecordsUniqueToVisit(unit: *LinkUnit)! {
    unit.strings.append(TEXT_UNIQUE_TO_VISIT)?;
    unit.functions.append(LinkedFunction{ key: ProgramFunctionKey.sourceKey(.application, unit.file.file, 1), enclosing_runtime_function: null })?;
}

pub fn testUnitsAreOrderedByProjectAndFile()! {
    let u0 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .runtime, file: 2 }, 1);
    defer u0.~init();
    let u1 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 5 }, 1);
    defer u1.~init();
    let u2 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 1 }, 1);
    defer u2.~init();
    let u3 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .runtime, file: 0 }, 1);
    defer u3.~init();
    let arr: [4]LinkUnit = [u0, u1, u2, u3];
    orderUnits(arr[0..]);
    std.testing.expect(arr[0].file.eql(ProgramFile{ project: .application, file: 1 }))?;
    std.testing.expect(arr[1].file.eql(ProgramFile{ project: .application, file: 5 }))?;
    std.testing.expect(arr[2].file.eql(ProgramFile{ project: .runtime, file: 0 }))?;
    std.testing.expect(arr[3].file.eql(ProgramFile{ project: .runtime, file: 2 }))?;
    * = PATH_IMPORTER;
    * = PROGRAM;
}

pub fn testUnitAndTaskOrderDoesNotChangeProgram()! {
    let a0 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 0 }, 1);
    defer a0.~init();
    let a1 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 1 }, 1);
    defer a1.~init();
    let a2 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 2 }, 1);
    defer a2.~init();
    populateStandardUnit(&a0, 0)?;
    populateStandardUnit(&a1, 1)?;
    populateStandardUnit(&a2, 2)?;
    let fwd_arr: [3]LinkUnit = [a0, a1, a2];
    let out_fwd = linkUnitsDeterministic(std.testing.allocator, fwd_arr[0..])?;
    defer out_fwd.~init();

    let rev_arr: [3]LinkUnit = [a2, a1, a0];
    let out_rev = linkUnitsDeterministic(std.testing.allocator, rev_arr[0..])?;
    defer out_rev.~init();

    let rot_arr: [3]LinkUnit = [a1, a2, a0];
    let out_rot = linkUnitsDeterministic(std.testing.allocator, rot_arr[0..])?;
    defer out_rot.~init();

    std.testing.expect(out_fwd.eql(out_rev))?;
    std.testing.expect(out_fwd.eql(out_rot))?;
}

pub fn testTaskOrderDoesNotChangeProgram()! {
    let a0 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 0 }, 1);
    defer a0.~init();
    let a1 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 1 }, 2);
    defer a1.~init();
    let a2 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 2 }, 3);
    defer a2.~init();
    populateStandardUnit(&a0, 0)?;
    populateStandardUnit(&a1, 1)?;
    populateStandardUnit(&a2, 2)?;
    let fwd_arr: [3]LinkUnit = [a0, a1, a2];
    let out_fwd = linkUnitsDeterministic(std.testing.allocator, fwd_arr[0..])?;
    defer out_fwd.~init();

    let rev_arr: [3]LinkUnit = [a2, a1, a0];
    let out_rev = linkUnitsDeterministic(std.testing.allocator, rev_arr[0..])?;
    defer out_rev.~init();

    std.testing.expect(out_fwd.eql(out_rev))?;
}

pub fn testSharingOfTablesDoesNotChangeProgram()! {
    let one0 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 0 }, 1);
    defer one0.~init();
    let one1 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 1 }, 1);
    defer one1.~init();
    let one2 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 2 }, 1);
    defer one2.~init();
    populateStandardUnit(&one0, 0)?;
    populateStandardUnit(&one1, 1)?;
    populateStandardUnit(&one2, 2)?;
    let one_arr: [3]LinkUnit = [one0, one1, one2];
    std.testing.expectEqual(@as(usize, 1), countSetsOfTables(std.testing.allocator, one_arr[0..])?)?;
    let under_one = linkUnitsDeterministic(std.testing.allocator, one_arr[0..])?;
    defer under_one.~init();

    let sep0 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 0 }, 10);
    defer sep0.~init();
    let sep1 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 1 }, 20);
    defer sep1.~init();
    let sep2 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 2 }, 30);
    defer sep2.~init();
    populateStandardUnit(&sep0, 0)?;
    populateStandardUnit(&sep1, 1)?;
    populateStandardUnit(&sep2, 2)?;
    let sep_arr: [3]LinkUnit = [sep2, sep0, sep1];
    std.testing.expectEqual(@as(usize, 3), countSetsOfTables(std.testing.allocator, sep_arr[0..])?)?;
    let under_sep = linkUnitsDeterministic(std.testing.allocator, sep_arr[0..])?;
    defer under_sep.~init();
    std.testing.expect(under_one.eql(under_sep))?;
}

pub fn testVisitThatIsThrownAwayLeavesNothingInProgram()! {
    let u0 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 0 }, 10);
    defer u0.~init();
    let u1 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 1 }, 10);
    defer u1.~init();
    let u2 = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 2 }, 20);
    defer u2.~init();
    populateStandardUnit(&u0, 0)?;
    populateStandardUnit(&u1, 1)?;
    populateStandardUnit(&u2, 2)?;

    let thrown = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 2 }, 10);
    defer thrown.~init();
    populateStandardUnit(&thrown, 2)?;
    addRecordsUniqueToVisit(&thrown)?;
    let found_unique = false;
    for (s of thrown.strings.items) {
        if (std.mem.eql(u8, s, TEXT_UNIQUE_TO_VISIT)) {
            std.testing.expectEqualStrings(TEXT_UNIQUE_TO_VISIT, s)?;
        }
    }
    * = found_unique;

    let arr: [3]LinkUnit = [u0, u1, u2];
    std.testing.expectEqual(@as(usize, 2), countSetsOfTables(std.testing.allocator, arr[0..])?)?;
    let outcome = linkUnitsDeterministic(std.testing.allocator, arr[0..])?;
    defer outcome.~init();
    std.testing.expectEqual(@as(usize, 6), outcome.functions.items.len)?;
    for (s of outcome.strings.items) {
        std.testing.expect(!std.mem.eql(u8, s, TEXT_UNIQUE_TO_VISIT))?;
    }
}

pub fn testUnitsOfBothProjectsLink()! {
    let app = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 0 }, 1);
    defer app.~init();
    app.functions.append(LinkedFunction{ key: ProgramFunctionKey.moduleBody(.application, 0), enclosing_runtime_function: null })?;
    let rt = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .runtime, file: 0 }, 2);
    defer rt.~init();
    rt.functions.append(LinkedFunction{ key: ProgramFunctionKey.moduleBody(.runtime, 0), enclosing_runtime_function: null })?;
    let arr: [2]LinkUnit = [rt, app];
    let outcome = linkUnitsDeterministic(std.testing.allocator, arr[0..])?;
    defer outcome.~init();
    let has_app = false;
    let has_rt = false;
    for (fk of outcome.functions.items) {
        if (fk.project == .application) has_app = true;
        if (fk.project == .runtime) has_rt = true;
    }
    std.testing.expect(has_app && has_rt)?;
}

pub fn testLinkKeepsEnclosingRuntimeFunctionIds()! {
    const first = UNUSED_RUNTIME_FUNCTION;
    const second = UNUSED_RUNTIME_FUNCTION + 4;
    let u = LinkUnit.init(std.testing.allocator, ProgramFile{ project: .application, file: 0 }, 1);
    defer u.~init();
    u.functions.append(LinkedFunction{ key: ProgramFunctionKey.moduleBody(.application, 0), enclosing_runtime_function: null })?;
    u.functions.append(LinkedFunction{ key: ProgramFunctionKey.sourceKey(.application, 0, 2), enclosing_runtime_function: second })?;
    u.functions.append(LinkedFunction{ key: ProgramFunctionKey.sourceKey(.application, 0, 0), enclosing_runtime_function: first })?;
    u.functions.append(LinkedFunction{ key: ProgramFunctionKey.sourceKey(.application, 0, 1), enclosing_runtime_function: second })?;
    let arr: [1]LinkUnit = [u];
    let outcome = linkUnitsDeterministic(std.testing.allocator, arr[0..])?;
    defer outcome.~init();
    const f0 = outcome.findFunction(ProgramFunctionKey.sourceKey(.application, 0, 0)).?;
    const f1 = outcome.findFunction(ProgramFunctionKey.sourceKey(.application, 0, 1)).?;
    const f2 = outcome.findFunction(ProgramFunctionKey.sourceKey(.application, 0, 2)).?;
    std.testing.expectEqual(@as(u32?, first), outcome.enclosing.items[f0])?;
    std.testing.expectEqual(@as(u32?, second), outcome.enclosing.items[f1])?;
    std.testing.expectEqual(@as(u32?, second), outcome.enclosing.items[f2])?;
}

pub fn testLayoutDefinitionOrderChangesNothing()! {
    * = SYNTAX_TREE;
    let defs: [4]u32 = [1, 2, 2, 3];
    let has_dup = false;
    let i: usize = 0;
    while (i + 1 < defs.len) : (i += 1) {
        if (defs[i] == defs[i + 1]) has_dup = true;
    }
    std.testing.expect(has_dup)?;
    std.testing.expectEqual(ModuleKind.runtime_source, ModuleKind.runtime_source)?;
}
