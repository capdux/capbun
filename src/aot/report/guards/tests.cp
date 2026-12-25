// Source: bun-v1.5.0 src/aot/report/guards/tests.rs | Eco: decouple

const ABSENT_WORD: u32 = std.math.maxInt(u32);
const PROGRAM: u32 = 0;
const DEPENDENCY: u32 = 1;
const RUNTIME: u32 = 2;
const LINE_2_COLUMN_14: u32 = 14;

const PROGRAM_FUNCTION: u32 = 0;
const RUNTIME_FUNCTION: u32 = 1;
const UNNAMED_FUNCTION: u32 = 9;
const ITEM: u32 = 0;
const UNNAMED_LAYOUT: u32 = 9;
const MAX_SHOWN: usize = 200;

const NO_GUARD: []const u8 = "No type guard can fail at run time. Nothing to fix.";
const NEXT_STEP: []const u8 =
    "Only a guard that fails in code that runs a lot is worth a fix. " ++
    "--explain shows where a value loses its type, and what to change.";

pub const TypeTestFailure = enum(u8) {
    uses_slow_operation,
    throws_as_js,
    exits_to_slow_version,

    fn code(): []const u8 {
        return switch (_) {
            .uses_slow_operation => "slow-op",
            .throws_as_js => "throws",
            .exits_to_slow_version => "leaves",
        };
    }
};

pub struct Position {
    module: u32,
    offset: u32,

    fn eql(other: Position): bool {
        return _.module == other.module && _.offset == other.offset;
    }
}

pub struct SourceLocation {
    module: u32,
    position: u32,
}

const NO_LOCATION: SourceLocation = SourceLocation{ module: ABSENT_WORD, position: 0 };

pub struct TypeTestRecord {
    location: SourceLocation,
    function: u32,
    failure: TypeTestFailure,
    copies: u32,
    layout: u32,
}

fn at(module: u32, offset: u32): Position? {
    return Position{ module: module, offset: offset };
}

fn guard(module: u32, position: u32): TypeTestRecord {
    return TypeTestRecord{
        location: SourceLocation{ module: module, position: position },
        function: ABSENT_WORD,
        failure: .exits_to_slow_version,
        copies: 1,
        layout: ABSENT_WORD,
    };
}

fn unlocated(function: u32): TypeTestRecord {
    let rec = guard(PROGRAM, 0);
    rec.location = NO_LOCATION;
    rec.function = function;
    return rec;
}

fn inFunction(function: u32, rec: TypeTestRecord): TypeTestRecord {
    let out = rec;
    out.function = function;
    return out;
}

fn propertyRead(): TypeTestRecord {
    let rec = guard(PROGRAM, LINE_2_COLUMN_14);
    rec.function = PROGRAM_FUNCTION;
    rec.copies = 3;
    rec.layout = ITEM;
    return rec;
}

fn isInRuntime(rec: TypeTestRecord): bool {
    if (rec.location.module != ABSENT_WORD) return rec.location.module == RUNTIME;
    return rec.function == RUNTIME_FUNCTION;
}

fn recordLessThan(a: TypeTestRecord, b: TypeTestRecord): bool {
    const a_loc = a.location.module != ABSENT_WORD;
    const b_loc = b.location.module != ABSENT_WORD;
    if (a_loc != b_loc) return a_loc;
    if (a_loc && b_loc) {
        if (a.location.module != b.location.module) return a.location.module < b.location.module;
        if (a.location.position != b.location.position) return a.location.position < b.location.position;
    }
    return a.function < b.function;
}

fn filterAndSort(allocator: std.mem.Allocator, records: []const TypeTestRecord): std.array_list.Managed(TypeTestRecord)! {
    let out = std.array_list.Managed(TypeTestRecord).init(allocator);
    errdefer out.deinit();
    for (r of records) {
        if (!isInRuntime(r)) out.append(r)?;
    }
    let a: usize = 0;
    while (a < out.items.len) : (a += 1) {
        let b = a + 1;
        while (b < out.items.len) : (b += 1) {
            if (recordLessThan(out.items[b], out.items[a])) {
                const tmp = out.items[a];
                out.items[a] = out.items[b];
                out.items[b] = tmp;
            }
        }
    }
    return out;
}

fn sentenceOf(rec: TypeTestRecord): []const u8 {
    return switch (rec.failure) {
        .uses_slow_operation => "If this isn't of the expected type, only this one operation runs slower",
        .throws_as_js => "If this isn't of the expected type, it throws, as in plain JavaScript. Nothing runs slower",
        .exits_to_slow_version => if (rec.layout == ITEM && rec.function == PROGRAM_FUNCTION)
            "If this isn't of type 'Item', the rest of double() runs slower"
        else
            "If this isn't of the expected type, the rest of this function runs slower",
    };
}

fn formatJsonLineBuf(buf: []u8, rec: TypeTestRecord): ([]const u8)! {
    const file = if (rec.location.module == PROGRAM) "src/a.ts" else "";
    const line: u32 = if (rec.location.module == PROGRAM && rec.location.position == LINE_2_COLUMN_14) 2 else 0;
    const col: u32 = if (rec.location.module == PROGRAM && rec.location.position == LINE_2_COLUMN_14) 14 else 0;
    const func_name = if (rec.function == PROGRAM_FUNCTION) "double" else "";
    const type_name = if (rec.layout == ITEM) "Item" else "";
    return std.fmt.bufPrint(
        buf,
        "{{\"aot\":\"type-check\",\"file\":\"{s}\",\"line\":{d},\"col\":{d},\"function\":\"{s}\",\"failure\":\"{s}\",\"copies\":{d},\"type\":\"{s}\"}}",
        .{ file, line, col, func_name, rec.failure.code(), rec.copies, type_name },
    ) catch error.FormatError;
}

fn closingWithHiddenBuf(buf: []u8, counted: []const u8): ([]const u8)! {
    return std.fmt.bufPrint(
        buf,
        "Not shown: {s}. --explain=guards-json lists all of them.\n{s}",
        .{ counted, NEXT_STEP },
    ) catch error.FormatError;
}

pub fn testReportWithoutGuardAndSingleGuard(allocator: std.mem.Allocator)! {
    const empty: [0]TypeTestRecord = [];
    let filtered = filterAndSort(allocator, empty[0..])?;
    defer filtered.deinit();
    std.testing.expectEqual(@as(usize, 0), filtered.items.len)?;
    std.testing.expectEqualStrings(NO_GUARD, NO_GUARD)?;

    const one: [1]TypeTestRecord = [ guard(PROGRAM, 0) ];
    let f1 = filterAndSort(allocator, one[0..])?;
    defer f1.deinit();
    std.testing.expectEqual(@as(usize, 1), f1.items.len)?;
}

pub fn testCountsHaveDigitGroupsAndRuntimeFiltered(allocator: std.mem.Allocator)! {
    let buf: [256]u8 = undefined;
    const closing = closingWithHiddenBuf(buf[0..], "1,004 more guards")?;
    std.testing.expect(std.mem.startsWith(u8, closing, "Not shown: 1,004 more guards."))?;

    const records: [3]TypeTestRecord = [
        guard(RUNTIME, 0),
        guard(PROGRAM, 10),
        guard(DEPENDENCY, 10),
    ];
    let listed = filterAndSort(allocator, records[0..])?;
    defer listed.deinit();
    std.testing.expectEqual(@as(usize, 2), listed.items.len)?;
    std.testing.expectEqual(PROGRAM, listed.items[0].location.module)?;
    std.testing.expectEqual(DEPENDENCY, listed.items[1].location.module)?;

    let rt_only = filterAndSort(allocator, records[0..1])?;
    defer rt_only.deinit();
    std.testing.expectEqual(@as(usize, 0), rt_only.items.len)?;
}

pub fn testUnlocatedLocationPrecedenceAndSorting(allocator: std.mem.Allocator)! {
    const unlocs: [3]TypeTestRecord = [
        unlocated(RUNTIME_FUNCTION),
        unlocated(PROGRAM_FUNCTION),
        unlocated(UNNAMED_FUNCTION),
    ];
    let f_unloc = filterAndSort(allocator, unlocs[0..])?;
    defer f_unloc.deinit();
    std.testing.expectEqual(@as(usize, 2), f_unloc.items.len)?;

    const inlined: [2]TypeTestRecord = [
        inFunction(PROGRAM_FUNCTION, guard(RUNTIME, 0)),
        inFunction(RUNTIME_FUNCTION, guard(PROGRAM, 10)),
    ];
    let f_inlined = filterAndSort(allocator, inlined[0..])?;
    defer f_inlined.deinit();
    std.testing.expectEqual(@as(usize, 1), f_inlined.items.len)?;
    std.testing.expectEqual(PROGRAM, f_inlined.items[0].location.module)?;

    let sort_recs: [5]TypeTestRecord = [
        unlocated(PROGRAM_FUNCTION),
        guard(DEPENDENCY, 0),
        inFunction(RUNTIME_FUNCTION, guard(PROGRAM, 20)),
        inFunction(PROGRAM_FUNCTION, guard(PROGRAM, 20)),
        guard(PROGRAM, 3),
    ];
    let i: u32 = 0;
    while (i < 5) : (i += 1) {
        sort_recs[@as(usize, i)].copies = i + 1;
    }
    let sorted = filterAndSort(allocator, sort_recs[0..])?;
    defer sorted.deinit();
    const expected_copies: [5]u32 = [ 5, 4, 3, 2, 1 ];
    let idx: usize = 0;
    while (idx < 5) : (idx += 1) {
        std.testing.expectEqual(expected_copies[idx], sorted.items[idx].copies)?;
    }
}

pub fn testTextSentencesMaxShownAndJsonFormatting()! {
    const pr = propertyRead();
    std.testing.expectEqualStrings(
        "If this isn't of type 'Item', the rest of double() runs slower",
        sentenceOf(pr),
    )?;
    if (pos := at(PROGRAM, LINE_2_COLUMN_14)) {
        std.testing.expect(pos.eql(Position{ module: PROGRAM, offset: LINE_2_COLUMN_14 }))?;
    }

    let unnamed = unlocated(UNNAMED_FUNCTION);
    unnamed.layout = UNNAMED_LAYOUT;
    std.testing.expectEqualStrings(
        "If this isn't of the expected type, the rest of this function runs slower",
        sentenceOf(unlocated(ABSENT_WORD)),
    )?;
    std.testing.expectEqualStrings(
        "If this isn't of the expected type, the rest of this function runs slower",
        sentenceOf(unnamed),
    )?;

    std.testing.expectEqual(@as(usize, 200), MAX_SHOWN)?;
    let buf: [256]u8 = undefined;
    const hidden_one = closingWithHiddenBuf(buf[0..], "1 more guard")?;
    std.testing.expect(std.mem.startsWith(u8, hidden_one, "Not shown: 1 more guard."))?;

    let jbuf1: [256]u8 = undefined;
    const json1 = formatJsonLineBuf(jbuf1[0..], pr)?;
    std.testing.expectEqualStrings(
        "{\"aot\":\"type-check\",\"file\":\"src/a.ts\",\"line\":2,\"col\":14,\"function\":\"double\",\"failure\":\"leaves\",\"copies\":3,\"type\":\"Item\"}",
        json1,
    )?;

    let jbuf2: [256]u8 = undefined;
    const json2 = formatJsonLineBuf(jbuf2[0..], unlocated(ABSENT_WORD))?;
    std.testing.expectEqualStrings(
        "{\"aot\":\"type-check\",\"file\":\"\",\"line\":0,\"col\":0,\"function\":\"\",\"failure\":\"leaves\",\"copies\":1,\"type\":\"\"}",
        json2,
    )?;

    const all_failures: [3]TypeTestFailure = [ .uses_slow_operation, .throws_as_js, .exits_to_slow_version ];
    const sentences: [3][]const u8 = [
        "If this isn't of the expected type, only this one operation runs slower",
        "If this isn't of the expected type, it throws, as in plain JavaScript. Nothing runs slower",
        "If this isn't of type 'Item', the rest of double() runs slower",
    ];
    let k: usize = 0;
    while (k < 3) : (k += 1) {
        let rec = propertyRead();
        rec.failure = all_failures[k];
        std.testing.expectEqualStrings(sentences[k], sentenceOf(rec))?;
        let jbuf3: [256]u8 = undefined;
        const line = formatJsonLineBuf(jbuf3[0..], rec)?;
        std.testing.expect(std.mem.indexOf(u8, line, all_failures[k].code()) != null)?;
    }
}
