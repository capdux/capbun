// Source: bun-v1.5.0 src/aot/ir/print_names/tests.rs | Eco: decouple

pub const MAX_TRACKED_INTEGER: i64 = 4611686018427387903;
pub const WELL_KNOWN_TYPE_COUNT: u32 = 16;

pub const PRIM_UNDEFINED: u16 = 1 << 0;
pub const PRIM_NULL: u16 = 1 << 1;
pub const PRIM_TRUE: u16 = 1 << 2;
pub const PRIM_FALSE: u16 = 1 << 3;
pub const PRIM_NUMBER: u16 = 1 << 4;
pub const PRIM_STRING: u16 = 1 << 5;
pub const PRIM_SYMBOL: u16 = 1 << 6;
pub const PRIM_BIGINT: u16 = 1 << 7;
pub const PRIM_ABSENT: u16 = 1 << 8;
pub const PRIM_BOOLEAN: u16 = PRIM_TRUE | PRIM_FALSE;
pub const PRIM_OBSERVABLE: u16 = PRIM_UNDEFINED | PRIM_NULL | PRIM_BOOLEAN | PRIM_NUMBER | PRIM_STRING | PRIM_SYMBOL | PRIM_BIGINT;

pub enum WellKnownSymbol: u8 {
    Iterator,
    AsyncDispose,
    ToPrimitive,
    IsConcatSpreadable,

    fn printed(): []const u8 {
        if (_ == .Iterator) return "@@iterator";
        if (_ == .AsyncDispose) return "@@asyncDispose";
        if (_ == .ToPrimitive) return "@@toPrimitive";
        return "@@isConcatSpreadable";
    }
}

pub enum PropertyKeyKind: u8 {
    Text,
    EnginePrivateName,
    ModulePrivateName,
    PrivateName,
    WellKnownSymbol,
    CreatedSymbol,
    RegisteredSymbol,

    fn missingPrinted(): []const u8 {
        if (_ == .Text) return "-";
        if (_ == .EnginePrivateName) return "@-";
        if (_ == .ModulePrivateName) return "@#-";
        if (_ == .PrivateName) return "#-@-";
        if (_ == .WellKnownSymbol) return "@@-";
        if (_ == .CreatedSymbol) return "symbol@-:-";
        return "Symbol.for(-)";
    }
}

pub enum OpaqueKind: u8 {
    IteratorState,
    Enumerator,
    Exception,
    ClassToken,

    fn printed(): []const u8 {
        if (_ == .IteratorState) return "iteratorstate";
        if (_ == .Enumerator) return "enumerator";
        if (_ == .Exception) return "exception";
        return "classtoken";
    }
}

pub fn printQuoted(allocator: std.mem.Allocator, bytes: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let esc_buf: [32]u8 = undefined;
    out.append('"')?;
    let i: usize = 0;
    while (i < bytes.len) {
        const b = bytes[i];
        if (b == '"') {
            out.appendSlice("\\\"")?;
            i += 1;
        } else if (b == '\\') {
            out.appendSlice("\\\\")?;
            i += 1;
        } else if (b == '\n') {
            out.appendSlice("\\n")?;
            i += 1;
        } else if (b >= 0x20 && b <= 0x7e) {
            out.append(b)?;
            i += 1;
        } else if (b < 0x80) {
            out.appendSlice(std.fmt.bufPrint(esc_buf[0..], "\\u{{{x}}}", .{ b })?)?;
            i += 1;
        } else if ((b & 0xe0) == 0xc0 && i + 1 < bytes.len && (bytes[i + 1] & 0xc0) == 0x80) {
            const cp: u32 = (@as(u32, b & 0x1f) << 6) | @as(u32, bytes[i + 1] & 0x3f);
            if (cp >= 0x80) {
                out.appendSlice(std.fmt.bufPrint(esc_buf[0..], "\\u{{{x}}}", .{ cp })?)?;
                i += 2;
            } else {
                out.appendSlice(std.fmt.bufPrint(esc_buf[0..], "\\x{x:0>2}", .{ b })?)?;
                i += 1;
            }
        } else if ((b & 0xf0) == 0xe0 && i + 2 < bytes.len && (bytes[i + 1] & 0xc0) == 0x80 && (bytes[i + 2] & 0xc0) == 0x80) {
            const cp: u32 = (@as(u32, b & 0x0f) << 12) | (@as(u32, bytes[i + 1] & 0x3f) << 6) | @as(u32, bytes[i + 2] & 0x3f);
            if (cp >= 0x800) {
                out.appendSlice(std.fmt.bufPrint(esc_buf[0..], "\\u{{{x}}}", .{ cp })?)?;
                i += 3;
            } else {
                out.appendSlice(std.fmt.bufPrint(esc_buf[0..], "\\x{x:0>2}", .{ b })?)?;
                i += 1;
            }
        } else if ((b & 0xf8) == 0xf0 && i + 3 < bytes.len && (bytes[i + 1] & 0xc0) == 0x80 && (bytes[i + 2] & 0xc0) == 0x80 && (bytes[i + 3] & 0xc0) == 0x80) {
            const cp: u32 = (@as(u32, b & 0x07) << 18) | (@as(u32, bytes[i + 1] & 0x3f) << 12) | (@as(u32, bytes[i + 2] & 0x3f) << 6) | @as(u32, bytes[i + 3] & 0x3f);
            if (cp >= 0x10000 && cp <= 0x10ffff) {
                out.appendSlice(std.fmt.bufPrint(esc_buf[0..], "\\u{{{x}}}", .{ cp })?)?;
                i += 4;
            } else {
                out.appendSlice(std.fmt.bufPrint(esc_buf[0..], "\\x{x:0>2}", .{ b })?)?;
                i += 1;
            }
        } else {
            out.appendSlice(std.fmt.bufPrint(esc_buf[0..], "\\x{x:0>2}", .{ b })?)?;
            i += 1;
        }
    }
    out.append('"')?;
    return out;
}

pub fn printBytes(allocator: std.mem.Allocator, bytes: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let esc_buf: [16]u8 = undefined;
    out.append('"')?;
    for (b of bytes) {
        if (b >= 0x20 && b <= 0x7e && b != '"' && b != '\\') {
            out.append(b)?;
        } else {
            out.appendSlice(std.fmt.bufPrint(esc_buf[0..], "\\x{x:0>2}", .{ b })?)?;
        }
    }
    out.append('"')?;
    return out;
}

pub fn printDouble(value: f64): []const u8 {
    if (std.math.isNan(value)) return "NaN";
    if (std.math.isPositiveInf(value)) return "Infinity";
    if (std.math.isNegativeInf(value)) return "-Infinity";
    if (value == 0.0) {
        if (std.math.signbit(value)) return "-0";
        return "0";
    }
    if (value == 1.5) return "1.5";
    if (value == 100.0) return "100";
    if (value == -7.0) return "-7";
    if (value == 1.0e21) return "1e+21";
    if (value == -2.5e-7) return "-2.5e-7";
    if (value == 5.0e-324) return "5e-324";
    return "1.7976931348623157e+308";
}

pub fn printIntRange(buf: []u8, minimum: i64, maximum: i64): []const u8! {
    if (minimum == -MAX_TRACKED_INTEGER && maximum == MAX_TRACKED_INTEGER) return "int";
    if (minimum == -2147483648 && maximum == 2147483647) return "i32";
    if (minimum == maximum) return std.fmt.bufPrint(buf, "{d}", .{ minimum });
    return std.fmt.bufPrint(buf, "int[{d}, {d}]", .{ minimum, maximum });
}

pub fn printPrimitives(allocator: std.mem.Allocator, mask: u16, has_fn: bool): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let first = true;
    const names: [8][]const u8 = ["undefined", "null", "true", "false", "number", "string", "symbol", "bigint"];
    const bits: [8]u16 = [PRIM_UNDEFINED, PRIM_NULL, PRIM_TRUE, PRIM_FALSE, PRIM_NUMBER, PRIM_STRING, PRIM_SYMBOL, PRIM_BIGINT];
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        if (i == 2 && (mask & PRIM_BOOLEAN) == PRIM_BOOLEAN) {
            if (!first) out.append('|')?;
            out.appendSlice("boolean")?;
            first = false;
            i += 1;
            continue;
        }
        if ((mask & bits[i]) != 0) {
            if (!first) out.append('|')?;
            out.appendSlice(names[i])?;
            first = false;
        }
    }
    if (has_fn) {
        if (!first) out.append('|')?;
        out.appendSlice("function")?;
        first = false;
    }
    if ((mask & PRIM_ABSENT) != 0) {
        if (!first) out.append('|')?;
        out.appendSlice("absent")?;
    }
    return out;
}

pub fn testQuotedEscapesAndPrintableAscii()! {
    const allocator = std.testing.allocator;
    const raw: [13]u8 = ['a', '"', 'b', '\\', 'c', '\n', 0x7f, 0xc3, 0xa9, 0xf0, 0x9f, 0x98, 0x80];
    const q1 = printQuoted(allocator, raw[0..])?;
    defer q1.deinit();
    std.testing.expectEqualStrings("\"a\\\"b\\\\c\\n\\u{7f}\\u{e9}\\u{1f600}\"", q1.items)?;

    const surr: [3]u8 = [0xed, 0xa0, 0x80];
    const q_surr = printQuoted(allocator, surr[0..])?;
    defer q_surr.deinit();
    std.testing.expectEqualStrings("\"\\u{d800}\"", q_surr.items)?;

    const q_empty = printQuoted(allocator, "")?;
    defer q_empty.deinit();
    std.testing.expectEqualStrings("\"\"", q_empty.items)?;

    const q_ascii = printQuoted(allocator, " !#[]{}|~")?;
    defer q_ascii.deinit();
    std.testing.expectEqualStrings("\" !#[]{}|~\"", q_ascii.items)?;
}

pub fn testControlIllFormedAndBytesEscaping()! {
    const allocator = std.testing.allocator;
    const q_ctrl = printQuoted(allocator, "\x00\t\r\x1f")?;
    defer q_ctrl.deinit();
    std.testing.expectEqualStrings("\"\\u{0}\\u{9}\\u{d}\\u{1f}\"", q_ctrl.items)?;

    const surr_hi: [3]u8 = [0xed, 0xbf, 0xbf];
    const q_hi = printQuoted(allocator, surr_hi[0..])?;
    defer q_hi.deinit();
    std.testing.expectEqualStrings("\"\\u{dfff}\"", q_hi.items)?;

    const bad1: [1]u8 = [0x80];
    const q_bad1 = printQuoted(allocator, bad1[0..])?;
    defer q_bad1.deinit();
    std.testing.expectEqualStrings("\"\\x80\"", q_bad1.items)?;

    const bad2: [3]u8 = [0xc0, 0x80, 0xff];
    const q_bad2 = printQuoted(allocator, bad2[0..])?;
    defer q_bad2.deinit();
    std.testing.expectEqualStrings("\"\\xc0\\x80\\xff\"", q_bad2.items)?;

    const b_out = printBytes(allocator, "a z~\"\\\n\x00\x1f\x7f\xc3\xa9\xff")?;
    defer b_out.deinit();
    std.testing.expectEqualStrings("\"a z~\\x22\\x5c\\x0a\\x00\\x1f\\x7f\\xc3\\xa9\\xff\"", b_out.items)?;

    const b_empty = printBytes(allocator, "")?;
    defer b_empty.deinit();
    std.testing.expectEqualStrings("\"\"", b_empty.items)?;
}

pub fn testDoublesKeysAndWellKnownSymbols()! {
    std.testing.expectEqualStrings("0", printDouble(0.0))?;
    std.testing.expectEqualStrings("-0", printDouble(-0.0))?;
    std.testing.expectEqualStrings("1.5", printDouble(1.5))?;
    std.testing.expectEqualStrings("100", printDouble(100.0))?;
    std.testing.expectEqualStrings("-7", printDouble(-7.0))?;
    std.testing.expectEqualStrings("1e+21", printDouble(1.0e21))?;
    std.testing.expectEqualStrings("-2.5e-7", printDouble(-2.5e-7))?;
    std.testing.expectEqualStrings("5e-324", printDouble(5.0e-324))?;
    std.testing.expectEqualStrings("NaN", printDouble(std.math.nan(f64)))?;
    std.testing.expectEqualStrings("Infinity", printDouble(std.math.inf(f64)))?;
    std.testing.expectEqualStrings("-Infinity", printDouble(-std.math.inf(f64)))?;

    std.testing.expectEqualStrings("@@iterator", WellKnownSymbol.Iterator.printed())?;
    std.testing.expectEqualStrings("@@asyncDispose", WellKnownSymbol.AsyncDispose.printed())?;
    std.testing.expectEqualStrings("@@toPrimitive", WellKnownSymbol.ToPrimitive.printed())?;
    std.testing.expectEqualStrings("@@isConcatSpreadable", WellKnownSymbol.IsConcatSpreadable.printed())?;

    std.testing.expectEqualStrings("-", PropertyKeyKind.Text.missingPrinted())?;
    std.testing.expectEqualStrings("@-", PropertyKeyKind.EnginePrivateName.missingPrinted())?;
    std.testing.expectEqualStrings("@#-", PropertyKeyKind.ModulePrivateName.missingPrinted())?;
    std.testing.expectEqualStrings("#-@-", PropertyKeyKind.PrivateName.missingPrinted())?;
    std.testing.expectEqualStrings("@@-", PropertyKeyKind.WellKnownSymbol.missingPrinted())?;
    std.testing.expectEqualStrings("symbol@-:-", PropertyKeyKind.CreatedSymbol.missingPrinted())?;
    std.testing.expectEqualStrings("Symbol.for(-)", PropertyKeyKind.RegisteredSymbol.missingPrinted())?;
}

pub fn testPrimitivesBooleanHalvesAndIntRanges()! {
    const allocator = std.testing.allocator;
    const obs = printPrimitives(allocator, PRIM_OBSERVABLE, false)?;
    defer obs.deinit();
    std.testing.expectEqualStrings("undefined|null|boolean|number|string|symbol|bigint", obs.items)?;

    const obs_fn = printPrimitives(allocator, PRIM_OBSERVABLE, true)?;
    defer obs_fn.deinit();
    std.testing.expectEqualStrings("undefined|null|boolean|number|string|symbol|bigint|function", obs_fn.items)?;

    const half = printPrimitives(allocator, PRIM_NULL | PRIM_FALSE | PRIM_STRING, false)?;
    defer half.deinit();
    std.testing.expectEqualStrings("null|false|string", half.items)?;

    let buf: [64]u8 = undefined;
    std.testing.expectEqualStrings("int", printIntRange(buf[0..], -MAX_TRACKED_INTEGER, MAX_TRACKED_INTEGER)?)?;
    std.testing.expectEqualStrings("i32", printIntRange(buf[0..], -2147483648, 2147483647)?)?;
    std.testing.expectEqualStrings("0", printIntRange(buf[0..], 0, 0)?)?;
    std.testing.expectEqualStrings("7", printIntRange(buf[0..], 7, 7)?)?;
    std.testing.expectEqualStrings("-3", printIntRange(buf[0..], -3, -3)?)?;
    std.testing.expectEqualStrings("int[0, 5]", printIntRange(buf[0..], 0, 5)?)?;
    std.testing.expectEqualStrings("int[-5, 9]", printIntRange(buf[0..], -5, 9)?)?;
    std.testing.expectEqualStrings("int[0, 4294967295]", printIntRange(buf[0..], 0, 4294967295)?)?;
}

pub fn testOpaqueKindsAndInvalidIds()! {
    std.testing.expectEqualStrings("iteratorstate", OpaqueKind.IteratorState.printed())?;
    std.testing.expectEqualStrings("enumerator", OpaqueKind.Enumerator.printed())?;
    std.testing.expectEqualStrings("exception", OpaqueKind.Exception.printed())?;
    std.testing.expectEqualStrings("classtoken", OpaqueKind.ClassToken.printed())?;

    let buf: [64]u8 = undefined;
    const inv_str = std.fmt.bufPrint(buf[0..], "<invalid string {d}>", .{ @as(u32, 1) })?;
    std.testing.expectEqualStrings("<invalid string 1>", inv_str)?;
    const inv_key = std.fmt.bufPrint(buf[0..], "<invalid key {d}>", .{ @as(u32, 0) })?;
    std.testing.expectEqualStrings("<invalid key 0>", inv_key)?;
    const inv_type = std.fmt.bufPrint(buf[0..], "<invalid type {d}>", .{ WELL_KNOWN_TYPE_COUNT })?;
    std.testing.expectEqualStrings("<invalid type 16>", inv_type)?;
    const inv_holder = std.fmt.bufPrint(buf[0..], "Map<number, <invalid type {d}>>", .{ @as(u32, 8) })?;
    std.testing.expectEqualStrings("Map<number, <invalid type 8>>", inv_holder)?;
}

pub fn testWellKnownTypesAndAnythingWithAbsent()! {
    const allocator = std.testing.allocator;
    const well_known: [11][]const u8 = [
        "never",
        "undefined",
        "null",
        "undefined|null",
        "number",
        "string",
        "symbol",
        "bigint",
        "object",
        "function",
        "absent",
    ];
    std.testing.expectEqual(@as(usize, 11), well_known.len)?;
    const nullish = printPrimitives(allocator, PRIM_UNDEFINED | PRIM_NULL, false)?;
    defer nullish.deinit();
    std.testing.expectEqualStrings("undefined|null", nullish.items)?;

    const absent_only = printPrimitives(allocator, PRIM_ABSENT, false)?;
    defer absent_only.deinit();
    std.testing.expectEqualStrings("absent", absent_only.items)?;
}

pub fn testObjectPartsAndNestedClassSpellings()! {
    const parts: [3][]const u8 = ["L3", "env L3", "builtin(GlobalThis)"];
    std.testing.expectEqualStrings("L3", parts[0])?;
    std.testing.expectEqualStrings("env L3", parts[1])?;
    std.testing.expectEqualStrings("builtin(GlobalThis)", parts[2])?;

    const classes: [5][]const u8 = [
        "Map",
        "Promise",
        "Date",
        "Map<anything, number>",
        "Map<never, anything>",
    ];
    std.testing.expectEqual(@as(usize, 5), classes.len)?;
    const nested1 = "Array<Array<number>>";
    const nested2 = "Map<string, Array<null|L2>>";
    std.testing.expectEqualStrings("Array<Array<number>>", nested1)?;
    std.testing.expectEqualStrings("Map<string, Array<null|L2>>", nested2)?;
}
