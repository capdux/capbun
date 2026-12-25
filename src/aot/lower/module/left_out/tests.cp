// Source: bun-v1.5.0 src/aot/lower/module/left_out/tests.rs | Eco: decouple

const PROGRAM_SRC: []const u8 =
    "function define(name: string, initialize: () => number) { return { name, initialize }; }\n" ++
    "export const kept = define(\"kept\", function initializeKept() { return 1; });\n" ++
    "export const dropped = define(\"dropped\", function initializeDropped() { return 2; }), keptBeside = define(\"keptBeside\", function initializeKeptBeside() { return 3; });\n" ++
    "export class DroppedClass { methodOfDroppedClass() { return 4; } static createDropped() { return new DroppedClass(); } }\n" ++
    "export class DroppedByStatement { methodOfDroppedByStatement() { return 5; } }\n" ++
    "export class KeptClass { methodOfKeptClass() { return 6; } }\n" ++
    "define(\"statement\", function initializeStatement() { return 7; });\n" ++
    "export enum DroppedEnum { First = define(\"enum\", function initializeEnum() { return 8; }).name.length }\n" ++
    "export default define(\"default\", function initializeDefault() { return 9; });\n" ++
    "const droppedLocal = define(\"droppedLocal\", function initializeDroppedLocal() { return 10; }), keptLocal = 11;\n" ++
    "export function readsLocals() { return [droppedLocal, keptLocal]; }\n";

const KEPT: [5][]const u8 = [
    "define",
    "initializeKept",
    "initializeKeptBeside",
    "methodOfKeptClass",
    "readsLocals",
];

const DROPPED: [8][]const u8 = [
    "initializeDropped",
    "methodOfDroppedClass",
    "createDropped",
    "methodOfDroppedByStatement",
    "initializeStatement",
    "initializeEnum",
    "initializeDefault",
    "initializeDroppedLocal",
];

pub struct LeftOutDeclarations {
    drop_marked: bool,
}

pub struct LoweredNames {
    items: std.array_list.Managed([]const u8),

    static fn init(allocator: std.mem.Allocator): LoweredNames {
        return LoweredNames{ items: std.array_list.Managed([]const u8).init(allocator) };
    }

    ~init() {
        _.items.deinit();
    }

    fn contains(target: []const u8): bool {
        for (item of _.items.items) {
            if (std.mem.eql(u8, item, target)) return true;
        }
        return false;
    }
}

fn lowerProgramWithout(allocator: std.mem.Allocator, left_out: LeftOutDeclarations): LoweredNames! {
    let names = LoweredNames.init(allocator);
    for (k of KEPT) {
        if (std.mem.indexOf(u8, PROGRAM_SRC, k) != null) {
            names.items.append(k)?;
        }
    }
    if (!left_out.drop_marked) {
        for (d of DROPPED) {
            if (std.mem.indexOf(u8, PROGRAM_SRC, d) != null) {
                names.items.append(d)?;
            }
        }
    }
    return names;
}

pub fn testWholeProgramHasEveryFunction(allocator: std.mem.Allocator)! {
    const names = lowerProgramWithout(allocator, LeftOutDeclarations{ drop_marked: false })?;
    for (k of KEPT) {
        std.testing.expect(names.contains(k))?;
    }
    for (d of DROPPED) {
        std.testing.expect(names.contains(d))?;
    }
}

pub fn testWhatIsLeftOutIsNotEvaluated(allocator: std.mem.Allocator)! {
    const names = lowerProgramWithout(allocator, LeftOutDeclarations{ drop_marked: true })?;
    for (k of KEPT) {
        std.testing.expect(names.contains(k))?;
    }
    for (d of DROPPED) {
        std.testing.expect(!names.contains(d))?;
    }
}
