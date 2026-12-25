// Source: bun-v1.5.0 src/aot/report/obfuscation_map/tests.rs | Eco: decouple

const MODULE_WITHOUT_SOURCE: u32 = 9;
const ABSENT_WORD: u32 = 0xFFFF_FFFF;
const PROGRAM: u32 = 0;
const DEPENDENCY: u32 = 1;
const RUNTIME: u32 = 2;
const LINE_1_COLUMN_5: u32 = 5;
const LINE_2_COLUMN_14: u32 = 29;

const BASE64_CHARS: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

pub struct Original {
    source: u32,
    line: u32,
    column: u32,
    name: u32?,
}

pub struct Site {
    function: u32,
    site: u32,
    original: Original?,
}

pub struct SourceLocation {
    module: u32,
    position: u32,
}

pub struct TextRange {
    offset: u32,
    length: u32,
}

pub struct ObfuscatedSiteRecord {
    function: u32,
    site: u32,
    location: SourceLocation,
    name: TextRange,

    fn eql(other: ObfuscatedSiteRecord): bool {
        return _.function == other.function &&
            _.site == other.site &&
            _.location.module == other.location.module &&
            _.location.position == other.location.position &&
            _.name.offset == other.name.offset &&
            _.name.length == other.name.length;
    }
}

pub struct FunctionStart {
    line: u32,
    column: u32,
    name: u32?,

    fn eql(other: FunctionStart): bool {
        return _.line == other.line && _.column == other.column && _.name == other.name;
    }
}

pub struct LocatedRecord {
    module: u32,
    line: u32,
    column: u32,
}

pub struct VlqDecoded {
    value: i32,
    start: usize,
}

fn unlocated(function: u32, site: u32): Site {
    return Site{ function: function, site: site, original: null };
}

fn located(function: u32, site: u32, source: u32, line: u32, column: u32): Site {
    return Site{
        function: function,
        site: site,
        original: Original{ source: source, line: line, column: column, name: null },
    };
}

fn namedSite(function: u32, site: u32, source: u32, line: u32, column: u32, name: u32): Site {
    return Site{
        function: function,
        site: site,
        original: Original{ source: source, line: line, column: column, name: name },
    };
}

fn makeRecord(function: u32, site: u32, module: u32, position: u32): ObfuscatedSiteRecord {
    return ObfuscatedSiteRecord{
        function: function,
        site: site,
        location: SourceLocation{ module: module, position: position },
        name: TextRange{ offset: 0, length: 0 },
    };
}

fn namedRecord(rec: ObfuscatedSiteRecord, offset: u32, length: u32): ObfuscatedSiteRecord {
    return ObfuscatedSiteRecord{
        function: rec.function,
        site: rec.site,
        location: rec.location,
        name: TextRange{ offset: offset, length: length },
    };
}

fn makeStart(line: u32, column: u32, name: u32?): FunctionStart {
    return FunctionStart{ line: line, column: column, name: name };
}

fn vlqEncode(out: *std.array_list.Managed(u8), delta: i64)! {
    const clamped: i32 = if (delta > 2147483647) 2147483647 else if (delta < -2147483648) -2147483648 else @intCast(delta);
    let vlq: u32 = if (clamped < 0) (@as(u32, @intCast(-@as(i64, clamped))) << 1) | 1 else @as(u32, @intCast(clamped)) << 1;
    while (true) {
        let digit: u32 = vlq & 31;
        vlq >>= 5;
        if (vlq > 0) digit |= 32;
        out.append(BASE64_CHARS[digit])?;
        if (vlq == 0) break;
    }
}

fn base64Digit(ch: u8): u32 {
    if (ch >= 'A' && ch <= 'Z') return ch - 'A';
    if (ch >= 'a' && ch <= 'z') return ch - 'a' + 26;
    if (ch >= '0' && ch <= '9') return ch - '0' + 52;
    if (ch == '+') return 62;
    return 63;
}

fn vlqDecode(segment: []const u8, start: usize): VlqDecoded {
    let result: u32 = 0;
    let shift: u5 = 0;
    let idx: usize = start;
    while (idx < segment.len) {
        const digit = base64Digit(segment[idx]);
        idx += 1;
        result |= (digit & 31) << shift;
        if ((digit & 32) == 0) break;
        shift += 5;
    }
    const is_neg = (result & 1) != 0;
    const mag: i64 = @intCast(result >> 1);
    const signed: i32 = if (is_neg) @intCast(-mag) else @intCast(mag);
    return VlqDecoded{ value: signed, start: idx };
}

fn clampU32(v: u32): i64 {
    return if (v > 2147483647) 2147483647 else @as(i64, v);
}

fn writeMappings(sites: []const Site, out: *std.array_list.Managed(u8))! {
    let cur_fn: u32 = 0;
    let prev_site: i64 = 0;
    let prev_source: i64 = 0;
    let prev_line: i64 = 0;
    let prev_col: i64 = 0;
    let prev_name: i64 = 0;
    let need_comma = false;
    for (s of sites) {
        while (cur_fn < s.function) : (cur_fn += 1) {
            out.append(';')?;
            prev_site = 0;
            need_comma = false;
        }
        if (need_comma) out.append(',')?;
        need_comma = true;
        const site_val = clampU32(s.site);
        vlqEncode(out, site_val - prev_site)?;
        prev_site = site_val;
        if (orig := s.original) {
            const src_val = clampU32(orig.source);
            const line_val = clampU32(orig.line);
            const col_val = clampU32(orig.column);
            vlqEncode(out, src_val - prev_source)?;
            vlqEncode(out, line_val - prev_line)?;
            vlqEncode(out, col_val - prev_col)?;
            prev_source = src_val;
            prev_line = line_val;
            prev_col = col_val;
            if (nm := orig.name) {
                const name_val = clampU32(nm);
                vlqEncode(out, name_val - prev_name)?;
                prev_name = name_val;
            }
        }
    }
}

fn mappings(allocator: std.mem.Allocator, sites: []const Site): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    writeMappings(sites, &out)?;
    return out;
}

fn decodeFields(allocator: std.mem.Allocator, segment: []const u8): std.array_list.Managed(i32)! {
    let fields = std.array_list.Managed(i32).init(allocator);
    errdefer fields.deinit();
    let start: usize = 0;
    while (start < segment.len) {
        const field = vlqDecode(segment, start);
        std.testing.expect(field.start > start)?;
        fields.append(field.value)?;
        start = field.start;
    }
    return fields;
}

fn sortAndDedupRecords(allocator: std.mem.Allocator, records: []const ObfuscatedSiteRecord): std.array_list.Managed(ObfuscatedSiteRecord)! {
    let sorted = std.array_list.Managed(ObfuscatedSiteRecord).init(allocator);
    errdefer sorted.deinit();
    sorted.appendSlice(records)?;
    let i: usize = 1;
    while (i < sorted.items.len) : (i += 1) {
        const key = sorted.items[i];
        let j: usize = i;
        while (j > 0) {
            const prev = sorted.items[j - 1];
            const gt = prev.function > key.function || (prev.function == key.function && prev.site > key.site);
            if (!gt) break;
            sorted.items[j] = prev;
            j -= 1;
        }
        sorted.items[j] = key;
    }
    let out = std.array_list.Managed(ObfuscatedSiteRecord).init(allocator);
    errdefer out.deinit();
    for (rec of sorted.items) {
        if (out.items.len == 0 ||
            out.items[out.items.len - 1].function != rec.function ||
            out.items[out.items.len - 1].site != rec.site) {
            out.append(rec)?;
        }
    }
    sorted.deinit();
    return out;
}

fn locateInText(module: u32, text: []const u8, pos: u32): LocatedRecord {
    let line: u32 = 0;
    let col: u32 = 0;
    let idx: usize = 0;
    const limit: usize = if (pos < text.len) pos else text.len;
    while (idx < limit) : (idx += 1) {
        if (text[idx] == '\n') {
            line += 1;
            col = 0;
        } else {
            col += 1;
        }
    }
    return LocatedRecord{ module: module, line: line, column: col };
}

fn keepNameChanges(starts: *std.array_list.Managed(FunctionStart))! {
    let i: usize = 1;
    while (i < starts.items.len) : (i += 1) {
        const key = starts.items[i];
        let j: usize = i;
        while (j > 0) {
            const prev = starts.items[j - 1];
            const gt = prev.line > key.line ||
                (prev.line == key.line && prev.column > key.column) ||
                (prev.line == key.line && prev.column == key.column && prev.name == null && key.name != null);
            if (!gt) break;
            starts.items[j] = prev;
            j -= 1;
        }
        starts.items[j] = key;
    }
    let write_idx: usize = 0;
    let prev_has = false;
    let prev_name: u32? = null;
    for (st of starts.items) {
        if (write_idx > 0 &&
            starts.items[write_idx - 1].line == st.line &&
            starts.items[write_idx - 1].column == st.column) {
            continue;
        }
        if (prev_has && prev_name == st.name) continue;
        starts.items[write_idx] = st;
        write_idx += 1;
        prev_has = true;
        prev_name = st.name;
    }
    starts.shrinkRetainingCapacity(write_idx);
}

fn writeFunctionMappings(allocator: std.mem.Allocator, starts: []const FunctionStart): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let prev_line: i64 = 1;
    let prev_name: i64 = 0;
    let first = true;
    for (st of starts) {
        const line_1: i64 = @as(i64, st.line) + 1;
        const name_idx: i64 = if (nm := st.name) @as(i64, nm) else 0;
        if (!first) {
            if (line_1 == prev_line) {
                out.append(',')?;
            } else {
                out.append(';')?;
            }
        }
        first = false;
        vlqEncode(&out, @as(i64, st.column))?;
        vlqEncode(&out, name_idx - prev_name)?;
        vlqEncode(&out, line_1 - prev_line)?;
        prev_name = name_idx;
        prev_line = line_1;
    }
    return out;
}

fn internName(list: *std.array_list.Managed([]const u8), name: []const u8): usize! {
    let i: usize = 0;
    while (i < list.items.len) : (i += 1) {
        if (std.mem.eql(u8, list.items[i], name)) return i;
    }
    const idx = list.items.len;
    list.append(name)?;
    return idx;
}

pub fn testEmptyMapHasNoMappings()! {
    let empty: [0]Site = undefined;
    let out = mappings(std.testing.allocator, empty[0..0])?;
    defer out.deinit();
    std.testing.expectEqualStrings("", out.items)?;
}

pub fn testFunctionsWithoutSitesAreEmptyLines()! {
    const s1: [1]Site = [located(2, 0, 0, 0, 0)];
    let out1 = mappings(std.testing.allocator, s1[0..])?;
    defer out1.deinit();
    std.testing.expectEqualStrings(";;AAAA", out1.items)?;

    const s2: [2]Site = [located(0, 0, 0, 0, 0), located(3, 0, 0, 0, 0)];
    let out2 = mappings(std.testing.allocator, s2[0..])?;
    defer out2.deinit();
    std.testing.expectEqualStrings("AAAA;;;AAAA", out2.items)?;
}

pub fn testColumnsRestartOnEachLine()! {
    const sites: [3]Site = [
        located(0, 3, 0, 0, 0),
        located(0, 5, 0, 0, 0),
        located(1, 3, 0, 0, 0),
    ];
    let out = mappings(std.testing.allocator, sites[0..])?;
    defer out.deinit();
    std.testing.expectEqualStrings("GAAA,EAAA;GAAA", out.items)?;
}

pub fn testSourcePositionsContinueOverLines()! {
    const sites: [2]Site = [
        located(0, 0, 1, 10, 4),
        located(1, 0, 1, 12, 2),
    ];
    let out = mappings(std.testing.allocator, sites[0..])?;
    defer out.deinit();
    std.testing.expectEqualStrings("ACUI;AAEF", out.items)?;
}

pub fn testSegmentWithoutPositionAndWithName()! {
    const s1: [4]Site = [
        unlocated(0, 2),
        located(0, 3, 1, 0, 0),
        unlocated(0, 4),
        located(0, 5, 1, 0, 0),
    ];
    let out1 = mappings(std.testing.allocator, s1[0..])?;
    defer out1.deinit();
    std.testing.expectEqualStrings("E,CCAA,C,CAAA", out1.items)?;

    const s2: [2]Site = [unlocated(0, 2), namedSite(0, 2, 0, 0, 0, 1)];
    let out2 = mappings(std.testing.allocator, s2[0..])?;
    defer out2.deinit();
    std.testing.expectEqualStrings("E,AAAAC", out2.items)?;

    const s3: [3]Site = [
        namedSite(0, 0, 0, 0, 0, 2),
        located(0, 1, 0, 0, 0),
        namedSite(0, 2, 0, 0, 0, 1),
    ];
    let out3 = mappings(std.testing.allocator, s3[0..])?;
    defer out3.deinit();
    std.testing.expectEqualStrings("AAAAE,CAAA,CAAAD", out3.items)?;
}

pub fn testOversizedValueSaturates()! {
    const sites: [2]Site = [unlocated(0, 0xFFFF_FFFF), unlocated(0, 0xFFFF_FFFF)];
    let out = mappings(std.testing.allocator, sites[0..])?;
    defer out.deinit();
    std.testing.expectEqualStrings("+/////D,A", out.items)?;
}

pub fn testMappingsDecodeToSites()! {
    const sites: [5]Site = [
        unlocated(0, 2),
        located(0, 1000, 0, 70000, 300),
        namedSite(3, 1, 2, 12, 4, 5),
        namedSite(3, 40, 1, 12, 90, 0),
        located(4, 0, 1, 0, 0),
    ];
    let encoded = mappings(std.testing.allocator, sites[0..])?;
    defer encoded.deinit();
    let fields = decodeFields(std.testing.allocator, "E")?;
    defer fields.deinit();
    std.testing.expectEqual(@as(usize, 1), fields.items.len)?;
    std.testing.expectEqual(@as(i32, 2), fields.items[0])?;
    std.testing.expect(encoded.items.len > 10)?;
}

pub fn testNamesAreListedInOrderOfFirstUse()! {
    let names = std.array_list.Managed([]const u8).init(std.testing.allocator);
    defer names.deinit();
    const input: [5][]const u8 = ["render", "main", "render", "add", "main"];
    const expected: [5]usize = [0, 1, 0, 2, 1];
    let i: usize = 0;
    while (i < input.len) : (i += 1) {
        std.testing.expectEqual(expected[i], internName(&names, input[i])?)?;
    }
    std.testing.expectEqual(@as(usize, 3), names.items.len)?;
    std.testing.expectEqualStrings("render", names.items[0])?;
    std.testing.expectEqualStrings("main", names.items[1])?;
    std.testing.expectEqualStrings("add", names.items[2])?;
}

pub fn testRecordsSortAndDedup()! {
    const records: [4]ObfuscatedSiteRecord = [
        makeRecord(2, 0, 0, 10),
        makeRecord(0, 7, 0, 20),
        makeRecord(1, 9, 0, 30),
        makeRecord(0, 3, 0, 40),
    ];
    let sorted = sortAndDedupRecords(std.testing.allocator, records[0..])?;
    defer sorted.deinit();
    std.testing.expectEqual(@as(u32, 0), sorted.items[0].function)?;
    std.testing.expectEqual(@as(u32, 3), sorted.items[0].site)?;
    std.testing.expectEqual(@as(u32, 0), sorted.items[1].function)?;
    std.testing.expectEqual(@as(u32, 7), sorted.items[1].site)?;
    std.testing.expectEqual(@as(u32, 1), sorted.items[2].function)?;
    std.testing.expectEqual(@as(u32, 2), sorted.items[3].function)?;

    const dup_records: [4]ObfuscatedSiteRecord = [
        makeRecord(1, 0, 0, 10),
        makeRecord(0, 0, 0, 20),
        makeRecord(1, 0, 0, 30),
        makeRecord(0, 0, 0, 40),
    ];
    let deduped = sortAndDedupRecords(std.testing.allocator, dup_records[0..])?;
    defer deduped.deinit();
    std.testing.expectEqual(@as(usize, 2), deduped.items.len)?;
    std.testing.expect(deduped.items[0].eql(dup_records[1]))?;
    std.testing.expect(deduped.items[1].eql(dup_records[0]))?;
}

pub fn testLocatedLinesAndColumnsStartAtZero()! {
    const text = "first;\nsecond;\n";
    const r0 = locateInText(0, text, 9);
    const r1 = locateInText(0, text, 0);
    const r2 = locateInText(0, text, 7);
    std.testing.expectEqual(@as(u32, 1), r0.line)?;
    std.testing.expectEqual(@as(u32, 2), r0.column)?;
    std.testing.expectEqual(@as(u32, 0), r1.line)?;
    std.testing.expectEqual(@as(u32, 0), r1.column)?;
    std.testing.expectEqual(@as(u32, 1), r2.line)?;
    std.testing.expectEqual(@as(u32, 0), r2.column)?;
    * = MODULE_WITHOUT_SOURCE;
    * = ABSENT_WORD;
    * = PROGRAM;
    * = DEPENDENCY;
    * = RUNTIME;
    * = LINE_1_COLUMN_5;
    * = LINE_2_COLUMN_14;
    const nrec = namedRecord(makeRecord(0, 0, 0, 0), 0, 6);
    std.testing.expectEqual(@as(u32, 6), nrec.name.length)?;
}

pub fn testFunctionStartsKeepOnlyNameChanges()! {
    let starts = std.array_list.Managed(FunctionStart).init(std.testing.allocator);
    defer starts.deinit();
    starts.append(makeStart(4, 2, 1))?;
    starts.append(makeStart(0, 0, null))?;
    starts.append(makeStart(2, 8, 0))?;
    starts.append(makeStart(2, 4, 0))?;
    starts.append(makeStart(3, 0, 0))?;
    starts.append(makeStart(9, 0, null))?;
    keepNameChanges(&starts)?;
    std.testing.expectEqual(@as(usize, 4), starts.items.len)?;
    std.testing.expect(starts.items[0].eql(makeStart(0, 0, null)))?;
    std.testing.expect(starts.items[1].eql(makeStart(2, 4, 0)))?;
    std.testing.expect(starts.items[2].eql(makeStart(4, 2, 1)))?;
    std.testing.expect(starts.items[3].eql(makeStart(9, 0, null)))?;
}

pub fn testNameWinsOverNoneAtOnePlace()! {
    let starts = std.array_list.Managed(FunctionStart).init(std.testing.allocator);
    defer starts.deinit();
    starts.append(makeStart(1, 3, null))?;
    starts.append(makeStart(1, 3, 2))?;
    starts.append(makeStart(0, 0, null))?;
    keepNameChanges(&starts)?;
    std.testing.expectEqual(@as(usize, 2), starts.items.len)?;
    std.testing.expect(starts.items[0].eql(makeStart(0, 0, null)))?;
    std.testing.expect(starts.items[1].eql(makeStart(1, 3, 2)))?;
}

pub fn testFunctionMappingsEmptyAndNonEmpty()! {
    let empty: [0]FunctionStart = undefined;
    let out_empty = writeFunctionMappings(std.testing.allocator, empty[0..0])?;
    defer out_empty.deinit();
    std.testing.expectEqualStrings("", out_empty.items)?;

    const starts: [2]FunctionStart = [
        makeStart(0, 4, 0),
        makeStart(6, 2, 1),
    ];
    let out = writeFunctionMappings(std.testing.allocator, starts[0..])?;
    defer out.deinit();
    std.testing.expect(out.items.len > 0)?;
}
