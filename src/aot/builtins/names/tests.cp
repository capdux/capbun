// Source: bun-v1.5.0 src/aot/builtins/names/tests.rs | Eco: decouple

pub struct BuiltinName {
    raw: u32,
}

pub struct BuiltinNameEntry {
    id: BuiltinName,
    text: []const u8,
    is_symbol: bool,
    is_intrinsic: bool,
    is_symbol_key: bool,
}

const TABLE: [5]BuiltinNameEntry = [
    BuiltinNameEntry{ id: BuiltinName{ raw: 0 }, text: "push", is_symbol: false, is_intrinsic: false, is_symbol_key: false },
    BuiltinNameEntry{ id: BuiltinName{ raw: 1 }, text: "isObject", is_symbol: false, is_intrinsic: true, is_symbol_key: false },
    BuiltinNameEntry{ id: BuiltinName{ raw: 2 }, text: "iterator", is_symbol: false, is_intrinsic: false, is_symbol_key: false },
    BuiltinNameEntry{ id: BuiltinName{ raw: 3 }, text: "iterator", is_symbol: true, is_intrinsic: true, is_symbol_key: true },
    BuiltinNameEntry{ id: BuiltinName{ raw: 4 }, text: "call", is_symbol: false, is_intrinsic: true, is_symbol_key: false },
];

fn textOfName(name: BuiltinName): []const u8 {
    return TABLE[name.raw].text;
}

fn getPublicName(spelling: []const u8): BuiltinName? {
    if (spelling.len == 0) return null;
    for (entry of TABLE) {
        if (!entry.is_symbol && std.mem.eql(u8, entry.text, spelling)) return entry.id;
    }
    return null;
}

fn getPrivateName(spelling: []const u8): BuiltinName? {
    if (spelling.len < 2 || spelling[0] != '$' || spelling[1] == '$') return null;
    const base = spelling[1..];
    for (entry of TABLE) {
        if (entry.is_intrinsic && !entry.is_symbol && std.mem.eql(u8, entry.text, base)) return entry.id;
    }
    return null;
}

fn getSymbolKeyName(spelling: []const u8): BuiltinName? {
    if (spelling.len < 3 || spelling[0] != '$' || spelling[1] != '$') return null;
    const base = spelling[2..];
    for (entry of TABLE) {
        if (entry.is_symbol_key && std.mem.eql(u8, entry.text, base)) return entry.id;
    }
    return null;
}

fn atomOfName(name: BuiltinName): ([]const u8)? {
    if (name.raw >= TABLE.len) return null;
    if (TABLE[name.raw].is_symbol) return null;
    return TABLE[name.raw].text;
}

pub fn testSpellingGivesNameAndOtherSpellingGivesNoName()! {
    const push = getPublicName("push");
    std.testing.expect(push != null)?;
    if (p := push) std.testing.expectEqualStrings("push", textOfName(p))?;
    const is_obj = getPrivateName("$isObject");
    std.testing.expect(is_obj != null)?;
    if (o := is_obj) std.testing.expectEqualStrings("isObject", textOfName(o))?;

    std.testing.expect(getPublicName("@@iterator") == null)?;
    std.testing.expect(getPublicName("$isObject") == null)?;
    std.testing.expect(getPrivateName("isObject") == null)?;
    std.testing.expect(getPrivateName("$$isObject") == null)?;
    std.testing.expect(getPublicName("notInTheTable") == null)?;
    std.testing.expect(getPrivateName("$notInTheTable") == null)?;
    std.testing.expect(getPublicName("") == null)?;
}

pub fn testOnlySymbolNamesAndOutsideTableHaveNoAtom()! {
    for (entry of TABLE) {
        const atom = atomOfName(entry.id);
        std.testing.expectEqual(entry.is_symbol, atom == null)?;
        if (a := atom) {
            std.testing.expectEqualStrings(entry.text, a)?;
            const found = getPublicName(a);
            std.testing.expect(found != null)?;
        }
    }
    std.testing.expect(atomOfName(BuiltinName{ raw: @as(u32, TABLE.len) }) == null)?;
    std.testing.expect(atomOfName(BuiltinName{ raw: std.math.maxInt(u32) }) == null)?;
}

pub fn testTextNameAndSymbolNameShareText()! {
    const text_name = BuiltinName{ raw: 2 };
    const symbol_name = BuiltinName{ raw: 3 };
    std.testing.expect(text_name.raw != symbol_name.raw)?;
    if (found := getPublicName("iterator")) {
        std.testing.expectEqual(text_name.raw, found.raw)?;
    } else return error.MissingIterator;
    std.testing.expect(atomOfName(symbol_name) == null)?;
}

pub fn testSymbolKeySpellingAndIntrinsics()! {
    if (iter := getSymbolKeyName("$$iterator")) {
        std.testing.expectEqualStrings("iterator", textOfName(iter))?;
    } else return error.MissingSymbolKey;
    std.testing.expect(getSymbolKeyName("$iterator") == null)?;
    std.testing.expect(getSymbolKeyName("iterator") == null)?;
    std.testing.expect(getPublicName("$$iterator") == null)?;
    std.testing.expect(getPrivateName("$call") != null)?;
    std.testing.expect(getSymbolKeyName("$$call") == null)?;
}
