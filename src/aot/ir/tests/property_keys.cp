// Source: bun-v1.5.0 src/aot/ir/tests/property_keys.rs | Eco: decouple

import ids from "../ids.cp";
import pk from "../property_keys.cp";

pub const LayoutId = ids.LayoutId;
pub const ModuleId = ids.ModuleId;
pub const PropertyKeyId = ids.PropertyKeyId;
pub const StringId = ids.StringId;
pub const PropertyKey = pk.PropertyKey;
pub const PropertyKeyKind = pk.PropertyKeyKind;
pub const PropertyKeyTable = pk.PropertyKeyTable;
pub const WellKnownSymbol = pk.WellKnownSymbol;

const TEXT: StringId = StringId{ raw: 3 };
const OTHER_TEXT: StringId = StringId{ raw: 4 };
const OWNER: LayoutId = LayoutId{ raw: 5 };
const MODULE: ModuleId = ModuleId{ raw: 6 };
const CALL_NUMBER: u32 = 120;

fn keysOfEveryKind(): [7]PropertyKey {
    const result: [7]PropertyKey = [
        pk.propertyKeyFromText(TEXT),
        pk.propertyKeyFromEnginePrivateName(TEXT),
        pk.propertyKeyFromPrivateName(TEXT, OWNER),
        pk.propertyKeyFromWellKnownSymbol(.Iterator),
        pk.propertyKeyFromCreatedSymbol(MODULE, CALL_NUMBER, TEXT),
        pk.propertyKeyFromModulePrivateName(TEXT),
        pk.propertyKeyFromRegisteredSymbol(TEXT),
    ];
    return result;
}

fn internAll(
    allocator: std.mem.Allocator,
    table: *PropertyKeyTable,
    keys: []const PropertyKey,
): std.array_list.Managed(PropertyKeyId)! {
    let out = std.array_list.Managed(PropertyKeyId).init(allocator);
    errdefer out.deinit();
    for (key of keys) {
        const id = table.intern(key)?;
        out.append(id)?;
    }
    return out;
}

fn firstIds(allocator: std.mem.Allocator, count: usize): std.array_list.Managed(PropertyKeyId)! {
    let out = std.array_list.Managed(PropertyKeyId).init(allocator);
    errdefer out.deinit();
    let idx: usize = 0;
    while (idx < count) : (idx += 1) {
        out.append(PropertyKeyId{ raw: @as(u32, @intCast(idx)) })?;
    }
    return out;
}

pub fn testEqualKeysHaveOneId(allocator: std.mem.Allocator)! {
    let table = PropertyKeyTable.init(allocator);
    std.testing.expect(table.isEmpty())?;
    const keys = keysOfEveryKind();
    let ids_first = internAll(allocator, &table, keys[0..])?;
    defer ids_first.deinit();
    let ids_second = internAll(allocator, &table, keys[0..])?;
    defer ids_second.deinit();
    std.testing.expectEqualSlices(PropertyKeyId, ids_first.items, ids_second.items)?;
    std.testing.expectEqual(keys.len, table.len())?;
    std.testing.expect(!table.isEmpty())?;
}

pub fn testKindsOfOneTextAreDistinct(allocator: std.mem.Allocator)! {
    let table = PropertyKeyTable.init(allocator);
    const keys = keysOfEveryKind();
    let interned = internAll(allocator, &table, keys[0..])?;
    defer interned.deinit();
    let expected = firstIds(allocator, 7)?;
    defer expected.deinit();
    std.testing.expectEqualSlices(PropertyKeyId, expected.items, interned.items)?;
    const slice = table.asSlice();
    std.testing.expectEqual(PropertyKeyKind.ALL.len, slice.len)?;
    let i: usize = 0;
    while (i < slice.len) : (i += 1) {
        std.testing.expectEqual(PropertyKeyKind.ALL[i], slice[i].kind)?;
    }
}

pub fn testTextsOfOneKindAreDistinct(allocator: std.mem.Allocator)! {
    let table = PropertyKeyTable.init(allocator);
    const keys: [6]PropertyKey = [
        pk.propertyKeyFromText(TEXT),
        pk.propertyKeyFromText(OTHER_TEXT),
        pk.propertyKeyFromEnginePrivateName(TEXT),
        pk.propertyKeyFromEnginePrivateName(OTHER_TEXT),
        pk.propertyKeyFromWellKnownSymbol(.Iterator),
        pk.propertyKeyFromWellKnownSymbol(.AsyncIterator),
    ];
    let interned = internAll(allocator, &table, keys[0..])?;
    defer interned.deinit();
    let expected = firstIds(allocator, keys.len)?;
    defer expected.deinit();
    std.testing.expectEqualSlices(PropertyKeyId, expected.items, interned.items)?;
}

pub fn testPrivateNamesOfTwoOwnersAreDistinct(allocator: std.mem.Allocator)! {
    let table = PropertyKeyTable.init(allocator);
    const first = table.intern(pk.propertyKeyFromPrivateName(TEXT, OWNER))?;
    const second = table.intern(pk.propertyKeyFromPrivateName(TEXT, LayoutId{ raw: 9 }))?;
    std.testing.expect(first.raw != second.raw)?;
    const again = table.intern(pk.propertyKeyFromPrivateName(TEXT, OWNER))?;
    std.testing.expectEqual(first.raw, again.raw)?;
}

pub fn testCreatedSymbolsDifferByModuleAndCallNumber(allocator: std.mem.Allocator)! {
    let table = PropertyKeyTable.init(allocator);
    const keys: [3]PropertyKey = [
        pk.propertyKeyFromCreatedSymbol(MODULE, CALL_NUMBER, null),
        pk.propertyKeyFromCreatedSymbol(ModuleId{ raw: 7 }, CALL_NUMBER, null),
        pk.propertyKeyFromCreatedSymbol(MODULE, CALL_NUMBER + 1, null),
    ];
    let expected = firstIds(allocator, 3)?;
    defer expected.deinit();
    let first = internAll(allocator, &table, keys[0..])?;
    defer first.deinit();
    let second = internAll(allocator, &table, keys[0..])?;
    defer second.deinit();
    std.testing.expectEqualSlices(PropertyKeyId, expected.items, first.items)?;
    std.testing.expectEqualSlices(PropertyKeyId, expected.items, second.items)?;
}

pub fn testEqualDescriptionsDoNotMakeSitesEqual(allocator: std.mem.Allocator)! {
    let table = PropertyKeyTable.init(allocator);
    const first = table.intern(pk.propertyKeyFromCreatedSymbol(MODULE, 1, TEXT))?;
    const second = table.intern(pk.propertyKeyFromCreatedSymbol(MODULE, 2, TEXT))?;
    std.testing.expect(first.raw != second.raw)?;
}

pub fn testFindReturnsInternedKeysOnly(allocator: std.mem.Allocator)! {
    let table = PropertyKeyTable.init(allocator);
    const key = pk.propertyKeyFromText(TEXT);
    std.testing.expect(table.find(key) == null)?;
    const id = table.intern(key)?;
    std.testing.expectEqual(@as(PropertyKeyId?, id), table.find(key))?;
    std.testing.expect(table.find(pk.propertyKeyFromEnginePrivateName(TEXT)) == null)?;
    std.testing.expectEqual(@as(usize, 1), table.len())?;
}

pub fn testKeysAreStoredInIdOrder(allocator: std.mem.Allocator)! {
    let table = PropertyKeyTable.init(allocator);
    const keys = keysOfEveryKind();
    let interned = internAll(allocator, &table, keys[0..])?;
    defer interned.deinit();
    const stored = table.asSlice();
    std.testing.expectEqual(keys.len, stored.len)?;
    let i: usize = 0;
    while (i < keys.len) : (i += 1) {
        std.testing.expect(pk.propertyKeyEql(table.get(interned.items[i]), keys[i]))?;
    }
}

pub fn testIdsSurviveIndexGrowth(allocator: std.mem.Allocator)! {
    let table = PropertyKeyTable.init(allocator);
    let idx: u32 = 0;
    while (idx < 2000) : (idx += 1) {
        const key = pk.propertyKeyFromText(StringId{ raw: idx });
        const id = table.intern(key)?;
        std.testing.expectEqual(idx, id.raw)?;
    }
    let check: u32 = 0;
    while (check < 2000) : (check += 1) {
        const key = pk.propertyKeyFromText(StringId{ raw: check });
        const found = table.find(key);
        std.testing.expect(found != null)?;
        std.testing.expectEqual(check, found.?.raw)?;
    }
    std.testing.expectEqual(@as(usize, 2000), table.len())?;
}

pub fn testConstructorsLeaveOtherFieldsAbsent()! {
    const keys = keysOfEveryKind();
    const expected_text = PropertyKey{
        kind: .Text,
        text: TEXT,
        owner: null,
        symbol: null,
        module: null,
        call_number: null,
    };
    std.testing.expect(pk.propertyKeyEql(keys[0], expected_text))?;
    std.testing.expectEqual(PropertyKeyKind.EnginePrivateName, keys[1].kind)?;
    std.testing.expectEqual(@as(LayoutId?, OWNER), keys[2].owner)?;
    std.testing.expectEqual(@as(WellKnownSymbol?, .Iterator), keys[3].symbol)?;
    std.testing.expect(keys[3].text == null)?;
    std.testing.expectEqual(@as(ModuleId?, MODULE), keys[4].module)?;
    std.testing.expectEqual(@as(u32?, CALL_NUMBER), keys[4].call_number)?;
    std.testing.expectEqual(PropertyKeyKind.ModulePrivateName, keys[5].kind)?;
    std.testing.expectEqual(PropertyKeyKind.RegisteredSymbol, keys[6].kind)?;
    const without_desc = pk.propertyKeyFromCreatedSymbol(MODULE, CALL_NUMBER, null);
    std.testing.expect(without_desc.text == null)?;
}

pub fn testOnlyNamesHaveStringName()! {
    const keys = keysOfEveryKind();
    const expected: [7]StringId? = [ TEXT, TEXT, TEXT, null, null, TEXT, null ];
    let i: usize = 0;
    while (i < keys.len) : (i += 1) {
        const got = pk.propertyKeyStringName(keys[i]);
        if (exp := expected[i]) {
            std.testing.expect(got != null)?;
            std.testing.expectEqual(exp.raw, got.?.raw)?;
        } else {
            std.testing.expect(got == null)?;
        }
    }
}
