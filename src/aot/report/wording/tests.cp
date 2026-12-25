// Source: bun-v1.5.0 src/aot/report/wording/tests.rs | Eco: decouple

pub enum AllocationHeapCause: u8 {
    None,
    Escapes,
    DynamicProperty,
    Captured,
}

pub enum TypeOriginReason: u8 {
    BuiltinResult,
    CaughtException,
}

pub struct EscapeEntry {
    bit_mask: u32,
    sentence: []const u8,
}

fn assertAllDiffer(texts: []const []const u8)! {
    for (i of 0..texts.len) {
        for (j of 0..i) {
            std.testing.expect(!std.mem.eql(u8, texts[j], texts[i]))?;
        }
    }
}

fn heapCauseSentence(cause: AllocationHeapCause): ([]const u8)? {
    return switch (cause) {
        .None => null,
        .Escapes => "escapes the function",
        .DynamicProperty => "uses dynamic property access",
        .Captured => "captured by a closure",
    };
}

fn formatOriginMessage(reason: TypeOriginReason, name: []const u8, buf: []u8): []const u8! {
    if (reason == .CaughtException) {
        return std.fmt.bufPrint(buf, "A caught error can be anything", .{});
    }
    if (name.len == 0) {
        return std.fmt.bufPrint(buf, "The compiler can't tell what kind of value this is", .{});
    }
    return std.fmt.bufPrint(buf, "The compiler can't tell what {s} returns", .{ name });
}

pub fn testEachHeapCauseButNoneHasSentence()! {
    const all: [4]AllocationHeapCause = [ .None, .Escapes, .DynamicProperty, .Captured ];
    for (cause of all) {
        const sentence = heapCauseSentence(cause);
        std.testing.expectEqual(cause == .None, sentence == null)?;
    }
}

pub fn testEscapeReasonsCoverEveryBitInOrder()! {
    const reasons: [4]EscapeEntry = [
        EscapeEntry{ bit_mask: 1, sentence: "returned" },
        EscapeEntry{ bit_mask: 2, sentence: "stored" },
        EscapeEntry{ bit_mask: 4, sentence: "passed" },
        EscapeEntry{ bit_mask: 8, sentence: "thrown" },
    ];
    let covered: u32 = 0;
    for (bit of 0..reasons.len) {
        const expected_mask: u32 = @as(u32, 1) << @as(u5, @intCast(bit));
        std.testing.expectEqual(expected_mask, reasons[bit].bit_mask)?;
        covered |= reasons[bit].bit_mask;
    }
    std.testing.expectEqual(@as(u32, 0xF), covered)?;
}

pub fn testCodesOfOneTableDiffer()! {
    const codes: [6][]const u8 = [
        "inheritance",
        "dynamic-import",
        "bound-function",
        "data-file",
        "commonjs-exports",
        "decorator",
    ];
    assertAllDiffer(codes[0..])?;
}

pub fn testNameGoesWhereMessageHasPlaceAndFitsTerminal()! {
    let b1: [128]u8 = undefined;
    let b2: [128]u8 = undefined;
    let b3: [128]u8 = undefined;
    const m1 = formatOriginMessage(.BuiltinResult, "JSON.parse()", b1[0..])?;
    std.testing.expectEqualStrings("The compiler can't tell what JSON.parse() returns", m1)?;
    const m2 = formatOriginMessage(.BuiltinResult, "", b2[0..])?;
    std.testing.expectEqualStrings("The compiler can't tell what kind of value this is", m2)?;
    const m3 = formatOriginMessage(.CaughtException, "'error'", b3[0..])?;
    std.testing.expectEqualStrings("A caught error can be anything", m3)?;
    const msgs: [3][]const u8 = [ m1, m2, m3 ];
    for (m of msgs) {
        std.testing.expect("warn: ".len + m.len <= 100)?;
    }
}
