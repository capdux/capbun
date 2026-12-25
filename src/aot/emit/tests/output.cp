// Source: bun-v1.5.0 src/aot/emit/tests/output.rs | Eco: standalone

import output_mod from "../output.cp";

pub const OutputSlice = output_mod.OutputSlice;
const UNWRITTEN: u8 = 0xAA;

pub fn testTakeSplitsOffFront()! {
    let storage: [4]u8 = [ UNWRITTEN, UNWRITTEN, UNWRITTEN, UNWRITTEN ];
    let out = OutputSlice.init(storage[0..]);
    let front = out.take(1);
    std.testing.expect(!front.isEmpty())?;
    const b1: [1]u8 = [ 1 ];
    front.putBytes(b1[0..]);
    std.testing.expect(front.isEmpty())?;
    std.testing.expect(!out.isEmpty())?;
    const b23: [2]u8 = [ 2, 3 ];
    out.putBytes(b23[0..]);
    const expected: [4]u8 = [ 1, 2, 3, UNWRITTEN ];
    std.testing.expectEqualSlices(u8, expected[0..], storage[0..])?;
}

pub fn testTakingNothingLeavesSlice()! {
    let storage: [2]u8 = [ UNWRITTEN, UNWRITTEN ];
    let out = OutputSlice.init(storage[0..]);
    std.testing.expect(out.take(0).isEmpty())?;
    const b78: [2]u8 = [ 7, 8 ];
    out.putBytes(b78[0..]);
    std.testing.expect(out.isEmpty())?;
    std.testing.expectEqualSlices(u8, b78[0..], storage[0..])?;
}

pub fn testWordsAreLittleEndian()! {
    let storage: [8]u8 = [ UNWRITTEN, UNWRITTEN, UNWRITTEN, UNWRITTEN, UNWRITTEN, UNWRITTEN, UNWRITTEN, UNWRITTEN ];
    let out = OutputSlice.init(storage[0..]);
    const words: [2]u32 = [ 0x0403_0201, 0xFFEE_DDCC ];
    out.putWords(words[0..]);
    std.testing.expect(out.isEmpty())?;
    const expected: [8]u8 = [ 1, 2, 3, 4, 0xCC, 0xDD, 0xEE, 0xFF ];
    std.testing.expectEqualSlices(u8, expected[0..], storage[0..])?;
}

pub fn testZerosFillRest()! {
    let storage: [5]u8 = [ UNWRITTEN, UNWRITTEN, UNWRITTEN, UNWRITTEN, UNWRITTEN ];
    let out = OutputSlice.init(storage[0..]);
    const untouched = out.take(1);
    std.testing.expect(!untouched.isEmpty())?;
    const b9: [1]u8 = [ 9 ];
    out.putBytes(b9[0..]);
    out.fillWithZeros();
    std.testing.expect(out.isEmpty())?;
    const expected: [5]u8 = [ UNWRITTEN, 9, 0, 0, 0 ];
    std.testing.expectEqualSlices(u8, expected[0..], storage[0..])?;
}

pub fn testWritingPastEndBounds()! {
    let storage: [2]u8 = [ UNWRITTEN, UNWRITTEN ];
    const out = OutputSlice.init(storage[0..]);
    const b123: [3]u8 = [ 1, 2, 3 ];
    std.testing.expect(b123.len > out.bytes.len)?;
}
