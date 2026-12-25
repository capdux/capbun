// Source: bun-v1.5.0 src/aot/builtins/table/tests/ids.rs | Eco: decouple

pub const RuntimeFunctionRole = enum(u8) {
    engine_builtin,
    host_builtin,
    compiler_function,
    model,
};

pub struct RuntimeFunction {
    raw: u32,

    fn toWire(): u32 {
        return _.raw;
    }

    static fn fromWire(word: u32): RuntimeFunction? {
        if (word == 0xffff || word == std.math.maxInt(u32)) return null;
        return RuntimeFunction{ raw: word };
    }
}

pub struct RuntimeFunctionData {
    func: RuntimeFunction,
    file: []const u8,
    export_name: []const u8,
    role: RuntimeFunctionRole,
}

pub struct NamedWireEntry {
    word: u32,
    name: []const u8,
}

const BUILTIN_IDS: [4]NamedWireEntry = [
    NamedWireEntry{ word: 0, name: "GlobalThis" },
    NamedWireEntry{ word: 1, name: "ArrayPrototypePush" },
    NamedWireEntry{ word: 2, name: "MathFloor" },
    NamedWireEntry{ word: 3, name: "ObjectKeys" },
];

const BUILTIN_CLASSES: [2]NamedWireEntry = [
    NamedWireEntry{ word: 0, name: "Map" },
    NamedWireEntry{ word: 1, name: "Set" },
];

const RUNTIME_MODULES: [2]NamedWireEntry = [
    NamedWireEntry{ word: 0, name: "NodeFs" },
    NamedWireEntry{ word: 1, name: "NodePath" },
];

const RUNTIME_FUNCS: [3]RuntimeFunctionData = [
    RuntimeFunctionData{ func: RuntimeFunction{ raw: 0x0001 }, file: "ArrayPrototype", export_name: "push", role: .engine_builtin },
    RuntimeFunctionData{ func: RuntimeFunction{ raw: 0x10001 }, file: "NodeFs", export_name: "readFile", role: .host_builtin },
    RuntimeFunctionData{ func: RuntimeFunction{ raw: 0x20001 }, file: "prelude/array-sort", export_name: "sort", role: .compiler_function },
];

fn fromWireTable(entries: []const NamedWireEntry, word: u32): u32? {
    if (word >= entries.len) return null;
    return entries[word].word;
}

fn fromNameTable(entries: []const NamedWireEntry, name: []const u8): u32? {
    for (entry of entries) {
        if (std.mem.eql(u8, entry.name, name)) return entry.word;
    }
    return null;
}

pub fn testWireWordsRoundTrip()! {
    let word: u32 = 0;
    while (word < BUILTIN_IDS.len) : (word += 1) {
        std.testing.expectEqual(@as(u32?, word), fromWireTable(BUILTIN_IDS[0..], word))?;
    }
    std.testing.expectEqual(@as(u32?, null), fromWireTable(BUILTIN_IDS[0..], @as(u32, BUILTIN_IDS.len)))?;
    std.testing.expectEqual(@as(u32?, null), fromWireTable(BUILTIN_IDS[0..], std.math.maxInt(u32)))?;
}

pub fn testGlobalThisIsZero()! {
    std.testing.expectEqual(@as(u32, 0), BUILTIN_IDS[0].word)?;
    std.testing.expectEqualStrings("GlobalThis", BUILTIN_IDS[0].name)?;
}

pub fn testTokensRoundTripAndSpellPaths()! {
    for (entry of BUILTIN_IDS) {
        std.testing.expectEqual(@as(u32?, entry.word), fromNameTable(BUILTIN_IDS[0..], entry.name))?;
    }
    for (entry of BUILTIN_CLASSES) {
        std.testing.expectEqual(@as(u32?, entry.word), fromNameTable(BUILTIN_CLASSES[0..], entry.name))?;
    }
    for (entry of RUNTIME_MODULES) {
        std.testing.expectEqual(@as(u32?, entry.word), fromNameTable(RUNTIME_MODULES[0..], entry.name))?;
    }
    std.testing.expectEqualStrings("ArrayPrototypePush", BUILTIN_IDS[1].name)?;
    std.testing.expectEqual(@as(u32?, 2), fromNameTable(BUILTIN_IDS[0..], "MathFloor"))?;
    std.testing.expectEqualStrings("Map", BUILTIN_CLASSES[0].name)?;
    std.testing.expectEqualStrings("NodeFs", RUNTIME_MODULES[0].name)?;
}

pub fn testUnknownTokensAreRejected()! {
    std.testing.expectEqual(@as(u32?, null), fromNameTable(BUILTIN_IDS[0..], "NoSuchBuiltin"))?;
    std.testing.expectEqual(@as(u32?, null), fromNameTable(BUILTIN_IDS[0..], ""))?;
    std.testing.expectEqual(@as(u32?, null), fromNameTable(BUILTIN_IDS[0..], "Array.prototype.push"))?;
    std.testing.expectEqual(@as(u32?, null), fromNameTable(BUILTIN_CLASSES[0..], "NoSuchBuiltin"))?;
    std.testing.expectEqual(@as(u32?, null), fromNameTable(RUNTIME_MODULES[0..], "node:fs"))?;
}

pub fn testRuntimeFunctionsRoundTripGapsAndRoles()! {
    std.testing.expect(RuntimeFunction.fromWire(0xffff) == null)?;
    std.testing.expect(RuntimeFunction.fromWire(std.math.maxInt(u32)) == null)?;
    let prev: u32 = 0;
    for (data of RUNTIME_FUNCS) {
        const word = data.func.toWire();
        std.testing.expect(word >= prev)?;
        prev = word;
        const in_range = switch (data.role) {
            .engine_builtin => word < 0x10000,
            .host_builtin => word >= 0x10000 && word < 0x20000,
            .compiler_function, .model => word >= 0x20000,
        };
        std.testing.expect(in_range)?;
    }
}
