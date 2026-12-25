// Source: bun-v1.5.0 src/aot/ir/property_keys.rs | Eco: standalone

import gen from "./generated.cp";
import ids from "./ids.cp";

pub const PropertyKey = gen.PropertyKey;
pub const PropertyKeyKind = gen.PropertyKeyKind;
pub const WellKnownSymbol = gen.WellKnownSymbol;
pub const LayoutId = ids.LayoutId;
pub const ModuleId = ids.ModuleId;
pub const PropertyKeyId = ids.PropertyKeyId;
pub const StringId = ids.StringId;

pub fn propertyKeyFromText(text: StringId): PropertyKey {
    let key = PropertyKey.default();
    key.kind = .Text;
    key.text = text;
    return key;
}

pub fn propertyKeyFromEnginePrivateName(text: StringId): PropertyKey {
    let key = PropertyKey.default();
    key.kind = .EnginePrivateName;
    key.text = text;
    return key;
}

pub fn propertyKeyFromModulePrivateName(text: StringId): PropertyKey {
    let key = PropertyKey.default();
    key.kind = .ModulePrivateName;
    key.text = text;
    return key;
}

pub fn propertyKeyFromPrivateName(text: StringId, owner: LayoutId): PropertyKey {
    let key = PropertyKey.default();
    key.kind = .PrivateName;
    key.text = text;
    key.owner = owner;
    return key;
}

pub fn propertyKeyFromWellKnownSymbol(symbol: WellKnownSymbol): PropertyKey {
    let key = PropertyKey.default();
    key.kind = .WellKnownSymbol;
    key.symbol = symbol;
    return key;
}

pub fn propertyKeyFromCreatedSymbol(module: ModuleId, call_number: u32, description: StringId?): PropertyKey {
    let key = PropertyKey.default();
    key.kind = .CreatedSymbol;
    key.text = description;
    key.module = module;
    key.call_number = call_number;
    return key;
}

pub fn propertyKeyFromRegisteredSymbol(text: StringId): PropertyKey {
    let key = PropertyKey.default();
    key.kind = .RegisteredSymbol;
    key.text = text;
    return key;
}

pub fn propertyKeyStringName(key: PropertyKey): StringId? {
    return switch (key.kind) {
        .WellKnownSymbol => null,
        .CreatedSymbol => null,
        .RegisteredSymbol => null,
        else => key.text,
    };
}

fn optWord(comptime I: type, id: I?): u64 {
    if (v := id) return @as(u64, v.toWord()) + 1;
    return 0;
}

fn optU32(val: u32?): u64 {
    if (v := val) return @as(u64, v) + 1;
    return 0;
}

fn optSymbol(sym: WellKnownSymbol?): u64 {
    if (s := sym) return @as(u64, @intFromEnum(s)) + 1;
    return 0;
}

fn cmpU64(a: u64, b: u64): std.math.Order {
    if (a < b) return .lt;
    if (a > b) return .gt;
    return .eq;
}

fn compareBehindText(first: PropertyKey, second: PropertyKey): std.math.Order {
    const o1 = cmpU64(optWord(LayoutId, first.owner), optWord(LayoutId, second.owner));
    if (o1 != .eq) return o1;
    const o2 = cmpU64(optSymbol(first.symbol), optSymbol(second.symbol));
    if (o2 != .eq) return o2;
    const o3 = cmpU64(optWord(ModuleId, first.module), optWord(ModuleId, second.module));
    if (o3 != .eq) return o3;
    return cmpU64(optU32(first.call_number), optU32(second.call_number));
}

pub fn comparePropertyKey(first: PropertyKey, second: PropertyKey): std.math.Order {
    const k1 = cmpU64(@as(u64, @intFromEnum(first.kind)), @as(u64, @intFromEnum(second.kind)));
    if (k1 != .eq) return k1;
    const t1 = cmpU64(optWord(StringId, first.text), optWord(StringId, second.text));
    if (t1 != .eq) return t1;
    return compareBehindText(first, second);
}

pub fn propertyKeyEql(a: PropertyKey, b: PropertyKey): bool {
    return comparePropertyKey(a, b) == .eq;
}

fn hashPropertyKey(key: PropertyKey): u64 {
    let h = std.hash.Wyhash.init(0);
    const words: [6]u64 = [
        @as(u64, @intFromEnum(key.kind)),
        optWord(StringId, key.text),
        optWord(LayoutId, key.owner),
        optSymbol(key.symbol),
        optWord(ModuleId, key.module),
        optU32(key.call_number),
    ];
    h.update(std.mem.sliceAsBytes(&words));
    return h.final();
}

pub struct PropertyKeyContext {
    fn hash(key: PropertyKey): u64 {
        * = _;
        return hashPropertyKey(key);
    }

    fn eql(a: PropertyKey, b: PropertyKey): bool {
        * = _;
        return propertyKeyEql(a, b);
    }
}

pub struct PropertyKeyTable {
    list: std.array_list.Managed(PropertyKey),
    ids: std.HashMap(PropertyKey, PropertyKeyId, PropertyKeyContext, std.hash_map.default_max_load_percentage),

    static fn init(allocator: std.mem.Allocator): PropertyKeyTable {
        return PropertyKeyTable{
            list: std.array_list.Managed(PropertyKey).init(allocator),
            ids: std.HashMap(PropertyKey, PropertyKeyId, PropertyKeyContext, std.hash_map.default_max_load_percentage).init(allocator),
        };
    }

    ~init() {
        _.ids.deinit();
        _.list.deinit();
    }

    static fn ofDistinctKeys(allocator: std.mem.Allocator, move keys: std.array_list.Managed(PropertyKey)): (PropertyKeyTable)! {
        let owned_keys = move keys;
        errdefer owned_keys.deinit();
        let map = std.HashMap(PropertyKey, PropertyKeyId, PropertyKeyContext, std.hash_map.default_max_load_percentage).init(allocator);
        errdefer map.deinit();
        map.ensureTotalCapacity(@intCast(owned_keys.items.len))?;
        let index: usize = 0;
        while (index < owned_keys.items.len) : (index += 1) {
            const key = owned_keys.items[index];
            std.debug.assert(!map.contains(key));
            const id = PropertyKeyId.new(index);
            map.putAssumeCapacityNoClobber(key, id);
        }
        return PropertyKeyTable{
            list: move owned_keys,
            ids: move map,
        };
    }

    fn intern(*_, key: PropertyKey): (PropertyKeyId)! {
        if (existing := _.ids.get(key)) {
            return existing;
        }
        const id = PropertyKeyId.new(_.list.items.len);
        _.list.append(key)?;
        _.ids.put(key, id)?;
        return id;
    }

    fn truncate(*_, length: usize) {
        if (_.list.items.len <= length) return;
        let index = length;
        while (index < _.list.items.len) : (index += 1) {
            * = _.ids.remove(_.list.items[index]);
        }
        _.list.shrinkRetainingCapacity(length);
    }

    fn find(key: PropertyKey): PropertyKeyId? {
        return _.ids.get(key);
    }

    fn get(id: PropertyKeyId): PropertyKey {
        return _.list.items[id.index()];
    }

    fn len(): usize {
        return _.list.items.len;
    }

    fn isEmpty(): bool {
        return _.list.items.len == 0;
    }

    fn asSlice(): []const PropertyKey {
        return _.list.items;
    }
}

fn makeTestKey(vals: [6]u32): PropertyKey {
    const text: StringId? = if (vals[1] > 0) StringId.fromWord(vals[1] - 1) else null;
    const owner: LayoutId? = if (vals[2] > 0) LayoutId.fromWord(vals[2] - 1) else null;
    const symbol: WellKnownSymbol? = if (vals[3] > 0) WellKnownSymbol.ALL[@as(usize, vals[3] - 1)] else null;
    const module: ModuleId? = if (vals[4] > 0) ModuleId.fromWord(vals[4] - 1) else null;
    const call_number: u32? = if (vals[5] > 0) vals[5] - 1 else null;
    return PropertyKey{
        kind: PropertyKeyKind.ALL[@as(usize, vals[0])],
        text: text,
        owner: owner,
        symbol: symbol,
        module: module,
        call_number: call_number,
    };
}

pub fn runPropertyKeysSelfTests(allocator: std.mem.Allocator)! {
    const k1 = makeTestKey([ 0, 1, 0, 0, 0, 0 ]);
    const k2 = makeTestKey([ 0, 2, 0, 0, 0, 0 ]);
    std.debug.assert(comparePropertyKey(k1, k2) == .lt);
    std.debug.assert(comparePropertyKey(k1, k1) == .eq);

    let keys = std.array_list.Managed(PropertyKey).init(allocator);
    let i: usize = 0;
    while (i < 5) : (i += 1) {
        keys.append(propertyKeyFromText(StringId.new(i)))?;
    }
    let table = PropertyKeyTable.ofDistinctKeys(allocator, move keys)?;
    defer table.~init();
    std.debug.assert(table.len() == 5);
    table.truncate(2);
    std.debug.assert(table.len() == 2);
    std.debug.assert(table.find(propertyKeyFromText(StringId.new(3))) == null);
    const re_id = table.intern(propertyKeyFromText(StringId.new(3)))?;
    std.debug.assert(re_id.index() == 2);
}
