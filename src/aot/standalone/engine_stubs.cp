// Source: bun-v1.5.0 src/aot/standalone/engine_stubs.rs | Eco: bun-only
@c pub struct Bytes { pointer: ([*]const u8!)?, length: usize }

pub type VoidCallback = *const fn (*!?) callconv(.c);
pub type SizeCallback = *const fn (*!?, u32) callconv(.c) usize;
pub type WriteCallback = *const fn (*!?, u32, ([*]u8!)?) callconv(.c);
pub type ReadPtrCallback = *const fn (*!?, u32) callconv(.c) ([*]const u8!)?;
pub type StringVisitorCallback = *const fn (*!?, Bytes, Bytes) callconv(.c);

export fn Bun__AOT__hasCompiler(): bool { return false; }

export fn Bun__AOT__initializeOptions(a0: *!?) {
    * = a0; @panic("Bun__AOT__initializeOptions: this program has no engine");
}
export fn Bun__AOT__applyOptionWord(a0: *!?, a1: Bytes, a2: ([*]u8!)?, a3: usize): usize {
    * = a0; * = a1; * = a2; * = a3;
    @panic("Bun__AOT__applyOptionWord: this program has no engine");
}
export fn Bun__AOT__compile(
    a0: Bytes, a1: *!?, a2: VoidCallback, a3: VoidCallback, a4: *!?, a5: *!?, a6: *!?,
    a7: SizeCallback, a8: WriteCallback, a9: ReadPtrCallback, a10: VoidCallback, a11: *!?, a12: Bytes,
): *!? {
    * = a0; * = a1; * = a2; * = a3; * = a4; * = a5; * = a6;
    * = a7; * = a8; * = a9; * = a10; * = a11; * = a12;
    @panic("Bun__AOT__compile: this program has no engine");
}
export fn Bun__AOT__resultSection(a0: *!?, a1: u32): Bytes {
    * = a0; * = a1; @panic("Bun__AOT__resultSection: this program has no engine");
}
export fn Bun__AOT__freeResult(a0: *!?) {
    * = a0; @panic("Bun__AOT__freeResult: this program has no engine");
}
export fn Bun__AOT__imageAlignment(): usize {
    @panic("Bun__AOT__imageAlignment: this program has no engine");
}
export fn Bun__AOT__relocateImage(a0: ([*]u8!)?, a1: usize, a2: u64) {
    * = a0; * = a1; * = a2; @panic("Bun__AOT__relocateImage: this program has no engine");
}
export fn Bun__AOT__readStoredStrings(a0: ([*]const u8!)?, a1: usize, a2: u8, a3: *!?, a4: StringVisitorCallback): u32 {
    * = a0; * = a1; * = a2; * = a3; * = a4;
    @panic("Bun__AOT__readStoredStrings: this program has no engine");
}
export fn Bun__AOT__describeDifferenceOfRuntime(a0: ([*]const u8!)?, a1: usize, a2: ([*]u8!)?, a3: usize): usize {
    * = a0; * = a1; * = a2; * = a3;
    @panic("Bun__AOT__describeDifferenceOfRuntime: this program has no engine");
}
export fn Bun__AOT__describeRegExpSyntaxError(a0: Bytes, a1: Bytes): Bytes {
    * = a0; * = a1; @panic("Bun__AOT__describeRegExpSyntaxError: this program has no engine");
}
export fn Bun__AOT__classifyRegExpLiteral(a0: Bytes, a1: Bytes): u32 {
    * = a0; * = a1; @panic("Bun__AOT__classifyRegExpLiteral: this program has no engine");
}
export fn Bun__AOT__describeRegExpConstructionError(a0: Bytes, a1: Bytes): Bytes {
    * = a0; * = a1; @panic("Bun__AOT__describeRegExpConstructionError: this program has no engine");
}
export fn Bun__WTFStringHashLatin1(a0: ([*]const u8!)?, a1: usize): u32 {
    * = a0; * = a1; @panic("Bun__WTFStringHashLatin1: this program has no engine");
}
export fn Bun__WTFStringHashUTF16(a0: ([*]const u16!)?, a1: usize): u32 {
    * = a0; * = a1; @panic("Bun__WTFStringHashUTF16: this program has no engine");
}
