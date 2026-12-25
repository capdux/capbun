// Source: bun-v1.5.0 src/aot/link/definitions/library_base_tests.rs | Eco: decouple

const MAIN: []const u8 =
    "import { EventEmitter } from \"node:events\";\n" ++
    "import { Readable } from \"node:stream\";\n" ++
    "class Bus extends EventEmitter { constructor() { super(); this.sent = 0; } }\n" ++
    "class Numbers extends Readable { constructor() { super(); this.n = 0; } }\n" ++
    "function Old() { EventEmitter.call(this); this.old = 1; }\n" ++
    "Object.setPrototypeOf(Old.prototype, EventEmitter.prototype);\n" ++
    "class Either extends (Math.random() < 0.5 ? EventEmitter : Readable) {}\n" ++
    "globalThis.kept = [new Bus(), new Numbers(), new Old(), new Either()];\n";

pub struct LayoutDef { name: []const u8, base: usize?, is_ctor_fn: bool, is_runtime: bool, fields: []const []const u8 }
pub struct BasePair { name: []const u8, base: []const u8 }

const EE_FIELDS: [2][]const u8 = [ "_events", "_eventsCount" ];
const STREAM_FIELDS: [3][]const u8 = [ "_events", "_eventsCount", "_readableState" ];
const BUS_FIELDS: [3][]const u8 = [ "_events", "_eventsCount", "sent" ];
const OLD_FIELDS: [3][]const u8 = [ "_events", "_eventsCount", "old" ];
const NUM_FIELDS: [4][]const u8 = [ "_events", "_eventsCount", "_readableState", "n" ];
const EMPTY_FIELDS: [0][]const u8 = [];

const LAYOUTS: [7]LayoutDef = [
    LayoutDef{ name: "EventEmitter", base: null, is_ctor_fn: true, is_runtime: true, fields: EE_FIELDS[0..] },
    LayoutDef{ name: "Stream", base: 0, is_ctor_fn: true, is_runtime: true, fields: EE_FIELDS[0..] },
    LayoutDef{ name: "Readable", base: 1, is_ctor_fn: true, is_runtime: true, fields: STREAM_FIELDS[0..] },
    LayoutDef{ name: "Bus", base: 0, is_ctor_fn: false, is_runtime: false, fields: BUS_FIELDS[0..] },
    LayoutDef{ name: "Old", base: 0, is_ctor_fn: false, is_runtime: false, fields: OLD_FIELDS[0..] },
    LayoutDef{ name: "Numbers", base: 2, is_ctor_fn: false, is_runtime: false, fields: NUM_FIELDS[0..] },
    LayoutDef{ name: "Either", base: null, is_ctor_fn: false, is_runtime: false, fields: EMPTY_FIELDS[0..0] },
];

fn findInstanceLayout(name: []const u8): LayoutDef {
    for (layout of LAYOUTS) {
        if (std.mem.eql(u8, layout.name, name)) return layout;
    }
    unreachable;
}

fn namesAbove(name: []const u8, allocator: std.mem.Allocator): std.array_list.Managed([]const u8)! {
    let names = std.array_list.Managed([]const u8).init(allocator);
    errdefer names.deinit();
    let base = findInstanceLayout(name).base;
    while (id := base) {
        const layout = LAYOUTS[id];
        std.testing.expect(layout.is_ctor_fn)?;
        std.testing.expect(layout.is_runtime)?;
        names.append(layout.name)?;
        base = layout.base;
    }
    return names;
}

pub fn testWhatExtendsLibraryFunctionHasItsLayoutAsBase(allocator: std.mem.Allocator)! {
    std.testing.expect(std.mem.indexOf(u8, MAIN, "EventEmitter") != null)?;
    let bus = namesAbove("Bus", allocator)?;
    defer bus.deinit();
    std.testing.expectEqual(@as(usize, 1), bus.items.len)?;
    std.testing.expectEqualStrings("EventEmitter", bus.items[0])?;
    let old = namesAbove("Old", allocator)?;
    defer old.deinit();
    std.testing.expectEqualStrings("EventEmitter", old.items[0])?;
    let nums = namesAbove("Numbers", allocator)?;
    defer nums.deinit();
    const chain: [3][]const u8 = [ "Readable", "Stream", "EventEmitter" ];
    std.testing.expectEqual(chain.len, nums.items.len)?;
    for (i of 0..chain.len) {
        std.testing.expectEqualStrings(chain[i], nums.items[i])?;
    }
    std.testing.expect(findInstanceLayout("Either").base == null)?;
}

pub fn testWhatIsBelowFunctionBeginsWithFieldsOfThatFunction()! {
    const pairs: [3]BasePair = [
        BasePair{ name: "Bus", base: "EventEmitter" },
        BasePair{ name: "Old", base: "EventEmitter" },
        BasePair{ name: "Numbers", base: "Readable" },
    ];
    for (pair of pairs) {
        const keys = findInstanceLayout(pair.name).fields;
        const base_keys = findInstanceLayout(pair.base).fields;
        std.testing.expect(base_keys.len > 0)?;
        for (i of 0..base_keys.len) {
            std.testing.expectEqualStrings(base_keys[i], keys[i])?;
        }
        std.testing.expectEqual(base_keys.len + 1, keys.len)?;
    }
}
