// Source: bun-v1.5.0 src/aot/ir/tests/mod.rs | Eco: decouple

import builder_mod from "../builder.cp";
import ids from "../ids.cp";
import print_mod from "../print.cp";
import program_mod from "../program.cp";
import testing_mod from "../testing.cp";

pub const FunctionBuilder = builder_mod.FunctionBuilder;
pub const FunctionId = ids.FunctionId;
pub const TypeId = ids.TypeId;
pub const Program = program_mod.Program;

const XORSHIFT_MUL: u64 = 0x2545_F491_4F6C_DD1D;

fn u64FromParts(hi: u32, lo: u32): u64 {
    return ((hi as u64) << 32) | (lo as u64);
}

pub struct Generator {
    state: u64,

    static fn init(seed: u64): Generator {
        return Generator{ state: seed | 1 };
    }

    fn next(*_): u64 {
        let s = _.state;
        s ^= s >> 12;
        s ^= s << 25;
        s ^= s >> 27;
        _.state = s;
        return s *% XORSHIFT_MUL;
    }

    fn below(*_, bound: usize): usize {
        return @as(usize, @intCast(_.next() >> 32)) % bound;
    }

    fn oneIn(*_, n: usize): bool {
        return _.below(n) == 0;
    }
}

pub fn testGeneratorIsDeterministic()! {
    let generator = Generator.init(1);
    const numbers: [4]u64 = [
        generator.next(),
        generator.next(),
        generator.next(),
        generator.next(),
    ];
    const expected: [4]u64 = [
        u64FromParts(0x47E4_CE4B, 0x896C_DD1D),
        u64FromParts(0xABCF_A6A8, 0xE079_651D),
        u64FromParts(0xB9D1_0D8F, 0xEB73_1F57),
        u64FromParts(0x4DB4_18A0, 0xBB1B_019D),
    ];
    for (i of 0..4) {
        std.testing.expectEqual(expected[i], numbers[i])?;
    }
    let same_seed = Generator.init(1);
    for (i of 0..4) {
        std.testing.expectEqual(numbers[i], same_seed.next())?;
    }
    let seed7 = Generator.init(7);
    std.testing.expect(seed7.next() != numbers[0])?;
    let seed0 = Generator.init(0);
    std.testing.expectEqual(numbers[0], seed0.next())?;
}

pub fn printAlone(allocator: std.mem.Allocator, function_text: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(function_text)?;
    return out;
}

pub fn assertGraph(allocator: std.mem.Allocator, expected: []const u8, actual: []const u8)! {
    let printed = printAlone(allocator, actual)?;
    defer printed.deinit();
    std.testing.expectEqualStrings(expected, printed.items)?;
}
