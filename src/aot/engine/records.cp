// Source: bun-v1.5.0 src/aot/engine/records.rs | Eco: standalone

import trim_decide from "../../trim/decide.cp";

pub const Feature = trim_decide.Feature;
pub const ABSENT_WORD: u32 = std.math.maxInt(u32);

pub struct ModuleId {
    raw: u32,

    static fn new(value: u32): ModuleId {
        return ModuleId{ raw: value };
    }

    fn index(): usize {
        return @as(usize, _.raw);
    }

    fn eql(other: ModuleId): bool {
        return _.raw == other.raw;
    }

    fn order(other: ModuleId): std.math.Order {
        return std.math.order(_.raw, other.raw);
    }
}

pub struct SourceLocation {
    module: u32,
    position: u32,
}

pub struct Position {
    module: ModuleId,
    offset: u32,

    fn eql(other: Position): bool {
        return _.module.eql(other.module) && _.offset == other.offset;
    }

    fn order(other: Position): std.math.Order {
        const mod_ord = _.module.order(other.module);
        if (mod_ord != .eq) return mod_ord;
        return std.math.order(_.offset, other.offset);
    }

    fn lessThan(other: Position): bool {
        return _.order(other) == .lt;
    }
}

pub struct BuiltinId {
    wire: u32,

    static const COUNT: u32 = 4096;
    static const GLOBAL_THIS_WIRE: u32 = 0;

    static fn fromWire(word: u32): BuiltinId? {
        if (word == ABSENT_WORD || word >= BuiltinId.COUNT) return null;
        return BuiltinId{ wire: word };
    }

    fn toWire(): u32 {
        return _.wire;
    }
}

pub fn optionalModuleIdFromWord(word: u32): ModuleId? {
    if (word == ABSENT_WORD) return null;
    return ModuleId.new(word);
}

pub fn positionOf(location: SourceLocation): Position? {
    const module = optionalModuleIdFromWord(location.module) ?? return null;
    return Position{
        module: module,
        offset: location.position,
    };
}

pub fn builtinOf(word: u32): BuiltinId? {
    return BuiltinId.fromWire(word);
}

pub fn featureOf(word: u32): Feature? {
    if (word > std.math.maxInt(u16)) return null;
    return Feature.fromIndex(@as(u16, @intCast(word)));
}
