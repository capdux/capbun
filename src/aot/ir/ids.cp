// Source: bun-v1.5.0 src/aot/ir/ids.rs | Eco: standalone

pub const ABSENT_WORD: u32 = std.math.maxInt(u32);

pub fn optionalIdFromWord(comptime I: type, word: u32): I? {
    if (word == ABSENT_WORD) return null;
    return I.fromWord(word);
}

pub fn optionalIdToWord(comptime I: type, id: I?): u32 {
    if (v := id) return v.toWord();
    return ABSENT_WORD;
}

pub fn optionalWord(word: u32?): u32 {
    if (v := word) {
        std.debug.assert(v != ABSENT_WORD);
        return v;
    }
    return ABSENT_WORD;
}

pub fn IdType(comptime prefix_str: string): type {
    return struct {
        const Self = @This();
        const PREFIX: string = prefix_str;
        word_plus_one: u32,

        static fn fromWord(word: u32): Self {
            const plus_one = word +% 1;
            if (plus_one == 0) @panic("the absent word is not an id");
            return Self{ word_plus_one: plus_one };
        }

        fn toWord(): u32 {
            return _.word_plus_one - 1;
        }

        static fn new(idx: usize): Self {
            std.debug.assert(idx < @as(usize, ABSENT_WORD));
            return Self.fromWord(@intCast(idx));
        }

        fn index(): usize {
            return @as(usize, _.toWord());
        }

        static fn default(): Self {
            return Self.fromWord(0);
        }

        fn eql(other: Self): bool {
            return _.word_plus_one == other.word_plus_one;
        }

        fn lessThan(other: Self): bool {
            return _.word_plus_one < other.word_plus_one;
        }

        fn order(other: Self): std.math.Order {
            return std.math.order(_.word_plus_one, other.word_plus_one);
        }

        fn hash(): u64 {
            return @as(u64, _.toWord());
        }

        fn format(writer: auto)! {
            writer.print("{s}{d}", .{ PREFIX, _.toWord() })?;
        }
    };
}

pub const ValueId = IdType("v");
pub const BlockId = IdType("b");
pub const StringId = IdType("s");
pub const PropertyKeyId = IdType("k");
pub const TypeId = IdType("t");
pub const TypeSiteId = IdType("w");
pub const ExpectedResultId = IdType("x");
pub const LayoutId = IdType("L");
pub const VariableId = IdType("g");
pub const ModuleId = IdType("m");
pub const ModuleFailureId = IdType("q");
pub const EvalScopeId = IdType("e");
pub const FunctionId = IdType("f");
pub const DataId = IdType("d");

comptime {
    std.debug.assert(@sizeOf(ValueId) == 4);
    std.debug.assert(@sizeOf(BlockId) == 4);
    std.debug.assert(@sizeOf(StringId) == 4);
    std.debug.assert(@sizeOf(PropertyKeyId) == 4);
    std.debug.assert(@sizeOf(TypeId) == 4);
    std.debug.assert(@sizeOf(TypeSiteId) == 4);
    std.debug.assert(@sizeOf(ExpectedResultId) == 4);
    std.debug.assert(@sizeOf(LayoutId) == 4);
    std.debug.assert(@sizeOf(VariableId) == 4);
    std.debug.assert(@sizeOf(ModuleId) == 4);
    std.debug.assert(@sizeOf(ModuleFailureId) == 4);
    std.debug.assert(@sizeOf(EvalScopeId) == 4);
    std.debug.assert(@sizeOf(FunctionId) == 4);
    std.debug.assert(@sizeOf(DataId) == 4);
}
