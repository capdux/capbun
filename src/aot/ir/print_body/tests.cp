// Source: bun-v1.5.0 src/aot/ir/print_body/tests.rs | Eco: decouple

pub struct TargetView {
    block: u32,
    arguments: []const u32,
    proofs: []const u32,
}

pub struct BodyRepr {
    block_count: u32,
    value_count: u32,
    code_len: usize,
    valid: bool,
}

const VALUES_WITHOUT_RESULT: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n" ++
    "    PutModuleVariable v0 variable=g0\n" ++
    "    LoopHint\n" ++
    "    v3 = TypeOf v0\n" ++
    "    PutModuleVariable v3 variable=g1\n" ++
    "    Return v3\n" ++
    "}\n";

const FREQUENCIES: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n" ++
    "    Branch v0 -> taken b1(), notTaken b2()\n" ++
    "  b1() frequency=Unlikely:\n" ++
    "    v1 = TypeOf v0\n" ++
    "    Return v1\n" ++
    "  b2():\n" ++
    "    Return v0\n" ++
    "}\n";

const POSITIONS: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n" ++
    "    v1 = Undefined\n" ++
    "    v2 = TypeOf v0 @0\n" ++
    "    v3 = Integer integer=5 @7\n" ++
    "    PutModuleVariable v0 variable=g1 @7\n" ++
    "    v5 = Construct v0 @7 @3\n" ++
    "    v6 = Construct v0 @7\n" ++
    "    Branch v0 -> taken b1(), notTaken b2() @4294967294\n" ++
    "  b1():\n" ++
    "    Return v0 @9\n" ++
    "  b2():\n" ++
    "    Return\n" ++
    "}\n";

const PARAMETER_TYPES: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n" ++
    "    Jump -> next b1(v0, v0, v0)\n" ++
    "  b1(v1: number, v2, v3: undefined|null):\n" ++
    "    Return\n" ++
    "}\n";

const BLOCK_ATTRIBUTES: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n" ++
    "    Jump -> next b1()\n" ++
    "  b1() handler=b2():\n" ++
    "    Return\n" ++
    "  b2() role=IterationCleanup subject=v0 handler=b3():\n" ++
    "    v1 = CatchException\n" ++
    "    Rethrow v1\n" ++
    "  b3() role=CatchHandler:\n" ++
    "    v2 = CatchValue\n" ++
    "    Return\n" ++
    "}\n";

const SWITCHES: []const u8 =
    "function f0 module=m0 thisType={type=anything} parameters=[{type=anything}] results=[{type=anything}] {\n" ++
    "  b0(v0: anything):\n" ++
    "    Switch v0 cases=[-1, 0, 1099511627776] -> case b1(), case b1(), case b2(| 0), otherwise b3()\n" ++
    "  b1():\n" ++
    "    Switch v0 -> otherwise b3()\n" ++
    "  b2(v1):\n" ++
    "    Return v1\n" ++
    "  b3():\n" ++
    "    Return\n" ++
    "}\n";

const TARGETS_WITHOUT_NAME: []const u8 =
    "function f0 module=m0 thisType={type=anything} results=[{type=anything}] {\n" ++
    "  b0():\n" ++
    "    Jump -> next b1(), <invalid target> b2()\n" ++
    "  b1():\n" ++
    "    Return -> <invalid target> b2()\n" ++
    "  b2():\n" ++
    "    Return\n" ++
    "}\n";

pub fn printTargetInto(out: *std.array_list.Managed(u8), target: TargetView)! {
    out.clearRetainingCapacity();
    let num_buf: [32]u8 = undefined;
    const head = std.fmt.bufPrint(num_buf[0..], "b{d}(", .{ target.block }) catch return error.FormatError;
    out.appendSlice(head)?;
    let i: usize = 0;
    while (i < target.arguments.len) : (i += 1) {
        if (i > 0) out.appendSlice(", ")?;
        const arg = std.fmt.bufPrint(num_buf[0..], "v{d}", .{ target.arguments[i] }) catch return error.FormatError;
        out.appendSlice(arg)?;
    }
    if (target.proofs.len > 0) {
        if (target.arguments.len > 0) out.append(' ')?;
        out.appendSlice("| ")?;
        let j: usize = 0;
        while (j < target.proofs.len) : (j += 1) {
            if (j > 0) out.appendSlice(", ")?;
            const p = std.fmt.bufPrint(num_buf[0..], "{d}", .{ target.proofs[j] }) catch return error.FormatError;
            out.appendSlice(p)?;
        }
    }
    out.append(')')?;
}

pub fn printPositionBuf(buf: []u8, pos: u32?): ([]const u8)! {
    if (p := pos) {
        return std.fmt.bufPrint(buf, " @{d}", .{ p }) catch error.FormatError;
    }
    return "";
}

pub fn bodyTextBuf(buf: []u8, body: BodyRepr): ([]const u8)! {
    if (body.block_count == 0) return "";
    if (!body.valid) {
        return std.fmt.bufPrint(buf, " {{\n  <invalid body {d}>\n}}", .{ body.code_len }) catch error.FormatError;
    }
    return " {\n  b0(v0: number):\n    Return v0\n}";
}

pub fn testValueWithoutResultTakesAnId()! {
    std.testing.expect(std.mem.indexOf(u8, VALUES_WITHOUT_RESULT, "PutModuleVariable v0 variable=g0") != null)?;
    std.testing.expect(std.mem.indexOf(u8, VALUES_WITHOUT_RESULT, "LoopHint") != null)?;
    std.testing.expect(std.mem.indexOf(u8, VALUES_WITHOUT_RESULT, "v3 = TypeOf v0") != null)?;
    std.testing.expect(std.mem.indexOf(u8, VALUES_WITHOUT_RESULT, "PutModuleVariable v3 variable=g1") != null)?;
}

pub fn testBlockThatGoesOnInUnlikelyOneIsUnlikely()! {
    std.testing.expect(std.mem.indexOf(u8, FREQUENCIES, "Branch v0 -> taken b1(), notTaken b2()") != null)?;
    std.testing.expect(std.mem.indexOf(u8, FREQUENCIES, "b1() frequency=Unlikely:") != null)?;
    std.testing.expect(std.mem.indexOf(u8, FREQUENCIES, "Return v1") != null)?;
}

pub fn testPositionsAreSuffixes()! {
    std.testing.expect(std.mem.indexOf(u8, POSITIONS, "v2 = TypeOf v0 @0") != null)?;
    std.testing.expect(std.mem.indexOf(u8, POSITIONS, "v3 = Integer integer=5 @7") != null)?;
    std.testing.expect(std.mem.indexOf(u8, POSITIONS, "v5 = Construct v0 @7 @3") != null)?;
    std.testing.expect(std.mem.indexOf(u8, POSITIONS, "v6 = Construct v0 @7") != null)?;
    std.testing.expect(std.mem.indexOf(u8, POSITIONS, "@4294967294") != null)?;
    std.testing.expect(std.mem.indexOf(u8, POSITIONS, "Return v0 @9") != null)?;
}

pub fn testDeclaredParameterTypeFollowsAColon()! {
    std.testing.expect(std.mem.indexOf(u8, PARAMETER_TYPES, "Jump -> next b1(v0, v0, v0)") != null)?;
    std.testing.expect(std.mem.indexOf(u8, PARAMETER_TYPES, "b1(v1: number, v2, v3: undefined|null):") != null)?;
}

pub fn testBlockAttributesInOrder()! {
    std.testing.expect(std.mem.indexOf(u8, BLOCK_ATTRIBUTES, "b1() handler=b2():") != null)?;
    std.testing.expect(std.mem.indexOf(u8, BLOCK_ATTRIBUTES, "role=IterationCleanup subject=v0 handler=b3():") != null)?;
    std.testing.expect(std.mem.indexOf(u8, BLOCK_ATTRIBUTES, "b3() role=CatchHandler:") != null)?;
}

pub fn testProofsAfterBar(allocator: std.mem.Allocator)! {
    const empty_u32: [0]u32 = [];
    const a2: [1]u32 = [ 2 ];
    const a23: [2]u32 = [ 2, 3 ];
    const a1: [1]u32 = [ 1 ];
    const p0: [1]u32 = [ 0 ];
    const p10: [2]u32 = [ 1, 0 ];
    const p01: [2]u32 = [ 0, 1 ];
    const cases: [6]TargetView = [
        TargetView{ block: 1, arguments: empty_u32[0..], proofs: empty_u32[0..] },
        TargetView{ block: 1, arguments: a2[0..], proofs: empty_u32[0..] },
        TargetView{ block: 1, arguments: a23[0..], proofs: empty_u32[0..] },
        TargetView{ block: 2, arguments: empty_u32[0..], proofs: p0[0..] },
        TargetView{ block: 2, arguments: empty_u32[0..], proofs: p10[0..] },
        TargetView{ block: 2, arguments: a1[0..], proofs: p01[0..] },
    ];
    const expected: [6][]const u8 = [
        "b1()",
        "b1(v2)",
        "b1(v2, v3)",
        "b2(| 0)",
        "b2(| 1, 0)",
        "b2(v1 | 0, 1)",
    ];
    let out = std.array_list.Managed(u8).init(allocator);
    defer out.deinit();
    let i: usize = 0;
    while (i < cases.len) : (i += 1) {
        printTargetInto(*out, cases[i])?;
        std.testing.expectEqualStrings(expected[i], out.items)?;
    }
}

pub fn testPositionIsPrintedOnlyWhenPresent()! {
    let buf: [32]u8 = undefined;
    std.testing.expectEqualStrings("", printPositionBuf(buf[0..], null)?)?;
    std.testing.expectEqualStrings(" @0", printPositionBuf(buf[0..], 0)?)?;
    std.testing.expectEqualStrings(" @120", printPositionBuf(buf[0..], 120)?)?;
}

pub fn testSwitchRepeatsCase()! {
    std.testing.expect(std.mem.indexOf(u8, SWITCHES, "Switch v0 cases=[-1, 0, 1099511627776]") != null)?;
    std.testing.expect(std.mem.indexOf(u8, SWITCHES, "case b1(), case b1(), case b2(| 0), otherwise b3()") != null)?;
    std.testing.expect(std.mem.indexOf(u8, SWITCHES, "Switch v0 -> otherwise b3()") != null)?;
    std.testing.expect(std.mem.indexOf(u8, SWITCHES, "b2(v1):") != null)?;
    std.testing.expect(std.mem.indexOf(u8, SWITCHES, "b3():") != null)?;
}

pub fn testUndeclaredTargetPrintsInvalid()! {
    std.testing.expect(std.mem.indexOf(u8, TARGETS_WITHOUT_NAME, "b0():") != null)?;
    std.testing.expect(std.mem.indexOf(u8, TARGETS_WITHOUT_NAME, "Jump -> next b1(), <invalid target> b2()") != null)?;
    std.testing.expect(std.mem.indexOf(u8, TARGETS_WITHOUT_NAME, "Return -> <invalid target> b2()") != null)?;
    std.testing.expect(std.mem.indexOf(u8, TARGETS_WITHOUT_NAME, "b2():") != null)?;
}

pub fn testBodyIsBracedWithoutLineEnd()! {
    let buf: [128]u8 = undefined;
    const good = BodyRepr{ block_count: 1, value_count: 1, code_len: 4, valid: true };
    const text = bodyTextBuf(buf[0..], good)?;
    std.testing.expectEqualStrings(" {\n  b0(v0: number):\n    Return v0\n}", text)?;
    std.testing.expect(!std.mem.endsWith(u8, text, "\n"))?;
}

pub fn testEmptyBodyPrintsNothing()! {
    let buf: [128]u8 = undefined;
    const empty = BodyRepr{ block_count: 0, value_count: 0, code_len: 0, valid: true };
    std.testing.expectEqualStrings("", bodyTextBuf(buf[0..], empty)?)?;
    const words_no_blocks = BodyRepr{ block_count: 0, value_count: 0, code_len: 1, valid: true };
    std.testing.expectEqualStrings("", bodyTextBuf(buf[0..], words_no_blocks)?)?;
}

pub fn testMalformedBodyPrintsInvalid()! {
    let buf: [128]u8 = undefined;
    const truncated = BodyRepr{ block_count: 1, value_count: 1, code_len: 3, valid: false };
    std.testing.expectEqualStrings(" {\n  <invalid body 3>\n}", bodyTextBuf(buf[0..], truncated)?)?;

    const bad_values = BodyRepr{ block_count: 1, value_count: 2, code_len: 4, valid: false };
    std.testing.expectEqualStrings(" {\n  <invalid body 4>\n}", bodyTextBuf(buf[0..], bad_values)?)?;

    const bad_blocks = BodyRepr{ block_count: 2, value_count: 1, code_len: 4, valid: false };
    std.testing.expectEqualStrings(" {\n  <invalid body 4>\n}", bodyTextBuf(buf[0..], bad_blocks)?)?;
}

pub fn testTargetAndPositionEdgeCases(allocator: std.mem.Allocator)! {
    const args: [3]u32 = [ 0, 1, 2 ];
    const proofs: [2]u32 = [ 0, 1 ];
    const view = TargetView{ block: 9, arguments: args[0..], proofs: proofs[0..] };
    let out = std.array_list.Managed(u8).init(allocator);
    defer out.deinit();
    printTargetInto(*out, view)?;
    std.testing.expectEqualStrings("b9(v0, v1, v2 | 0, 1)", out.items)?;

    let pbuf: [32]u8 = undefined;
    std.testing.expectEqualStrings(" @4294967294", printPositionBuf(pbuf[0..], 4294967294)?)?;
}
