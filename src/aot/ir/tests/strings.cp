// Source: bun-v1.5.0 src/aot/ir/tests/strings.rs | Eco: decouple

pub const HIGH_SURROGATE: [3]u8 = [ 0xED, 0xA0, 0xBD ];
pub const LOW_SURROGATE: [3]u8 = [ 0xED, 0xB8, 0x80 ];
pub const SURROGATE_PAIR: [6]u8 = [ 0xED, 0xA0, 0xBD, 0xED, 0xB8, 0x80 ];
pub const JOINED_PAIR: [4]u8 = [ 0xF0, 0x9F, 0x98, 0x80 ];

pub enum NameClass: u8 {
    Ordinary,
    Length,
    Index,
    CanonicalNumericString,
    Then,
}

pub enum InternalErrorKind: u8 {
    UnsortedList,
}

pub enum ProgramList: u8 {
    Modules,
}

pub struct CheckFailure {
    kind: InternalErrorKind,
    list: ProgramList,
    record: u32,
}

pub struct StringId {
    raw: u32,

    fn eql(other: StringId): bool {
        return _.raw == other.raw;
    }
}

pub struct StringEntry {
    offset: usize,
    len: usize,
    hash: u64,
    name_class: NameClass,
    is_builtin_proto: bool,
}

pub struct MiniStringTable {
    allocator: std.mem.Allocator,
    data: std.array_list.Managed(u8),
    entries: std.array_list.Managed(StringEntry),

    static fn init(allocator: std.mem.Allocator): MiniStringTable {
        return MiniStringTable{
            allocator: allocator,
            data: std.array_list.Managed(u8).init(allocator),
            entries: std.array_list.Managed(StringEntry).init(allocator),
        };
    }

    ~init() {
        _.data.deinit();
        _.entries.deinit();
    }

    static fn hashOf(input: []const u8): u64 {
        return std.hash.Wyhash.hash(0, input);
    }

    static fn classifyName(input: []const u8): NameClass {
        if (std.mem.eql(u8, input, "length")) return .Length;
        if (std.mem.eql(u8, input, "then")) return .Then;
        if (std.mem.eql(u8, input, "0")) return .Index;
        if (std.mem.eql(u8, input, "-0")) return .CanonicalNumericString;
        return .Ordinary;
    }

    static fn isCanonicalWtf8(input: []const u8): bool {
        let i: usize = 0;
        while (i + 5 < input.len) : (i += 1) {
            const is_hi = input[i] == 0xED && input[i + 1] >= 0xA0 && input[i + 1] <= 0xAF && (input[i + 2] & 0xC0) == 0x80;
            const is_lo = input[i + 3] == 0xED && input[i + 4] >= 0xB0 && input[i + 4] <= 0xBF && (input[i + 5] & 0xC0) == 0x80;
            if (is_hi && is_lo) return false;
        }
        return true;
    }

    fn canonicalize(input: []const u8, out: *std.array_list.Managed(u8))! {
        let i: usize = 0;
        while (i < input.len) {
            if (i + 5 < input.len) {
                const is_hi = input[i] == 0xED && input[i + 1] >= 0xA0 && input[i + 1] <= 0xAF && (input[i + 2] & 0xC0) == 0x80;
                const is_lo = input[i + 3] == 0xED && input[i + 4] >= 0xB0 && input[i + 4] <= 0xBF && (input[i + 5] & 0xC0) == 0x80;
                if (is_hi && is_lo) {
                    const hi: u32 = ((@as(u32, input[i] & 0x0F) << 12) | (@as(u32, input[i + 1] & 0x3F) << 6) | @as(u32, input[i + 2] & 0x3F));
                    const lo: u32 = ((@as(u32, input[i + 3] & 0x0F) << 12) | (@as(u32, input[i + 4] & 0x3F) << 6) | @as(u32, input[i + 5] & 0x3F));
                    const cp: u32 = 0x10000 + ((hi - 0xD800) << 10) + (lo - 0xDC00);
                    out.append(@as(u8, @intCast(0xF0 | (cp >> 18))))?;
                    out.append(@as(u8, @intCast(0x80 | ((cp >> 12) & 0x3F))))?;
                    out.append(@as(u8, @intCast(0x80 | ((cp >> 6) & 0x3F))))?;
                    out.append(@as(u8, @intCast(0x80 | (cp & 0x3F))))?;
                    i += 6;
                    continue;
                }
            }
            out.append(input[i])?;
            i += 1;
        }
    }

    fn get(id: StringId): []const u8 {
        const e = _.entries.items[@as(usize, id.raw)];
        return _.data.items[e.offset .. e.offset + e.len];
    }

    fn find(input: []const u8): StringId? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            if (std.mem.eql(u8, _.data.items[e.offset .. e.offset + e.len], input)) {
                return StringId{ raw: @as(u32, @intCast(i)) };
            }
        }
        return null;
    }

    fn intern(*_, raw_bytes: []const u8): StringId! {
        let canon = std.array_list.Managed(u8).init(_.allocator);
        defer canon.deinit();
        _.canonicalize(raw_bytes, *canon)?;
        const text = canon.items;
        if (existing := _.find(text)) return existing;
        const offset = _.data.items.len;
        _.data.appendSlice(text)?;
        const id = StringId{ raw: @as(u32, @intCast(_.entries.items.len)) };
        _.entries.append(StringEntry{
            offset: offset,
            len: text.len,
            hash: MiniStringTable.hashOf(text),
            name_class: MiniStringTable.classifyName(text),
            is_builtin_proto: std.mem.eql(u8, text, "prototype"),
        })?;
        return id;
    }

    fn len(): usize { return _.entries.items.len; }
    fn isEmpty(): bool { return _.entries.items.len == 0; }
    fn byteLen(): usize { return _.data.items.len; }
    fn bytes(): []const u8 { return _.data.items; }
    fn hash(id: StringId): u64 { return _.entries.items[@as(usize, id.raw)].hash; }
    fn nameClass(id: StringId): NameClass { return _.entries.items[@as(usize, id.raw)].name_class; }
    fn isBuiltinProto(id: StringId): bool { return _.entries.items[@as(usize, id.raw)].is_builtin_proto; }
}

fn utf16Order(a: []const u8, b: []const u8): std.math.Order {
    const a_supp = a.len == 4 && a[0] >= 0xF0;
    const b_supp = b.len == 4 && b[0] >= 0xF0;
    const a_bmp_hi = a.len == 3 && a[0] == 0xEF && a[1] == 0xBF && a[2] == 0xBF;
    const b_bmp_hi = b.len == 3 && b[0] == 0xEF && b[1] == 0xBF && b[2] == 0xBF;
    if (a_supp && b_bmp_hi) return .lt;
    if (a_bmp_hi && b_supp) return .gt;
    return std.mem.order(u8, a, b);
}

fn checkExportsOrder(tbl: *const MiniStringTable, exports: []const StringId, record: u32): CheckFailure? {
    let i: usize = 1;
    while (i < exports.len) : (i += 1) {
        const prev = tbl.get(exports[i - 1]);
        const curr = tbl.get(exports[i]);
        if (utf16Order(prev, curr) != .lt) {
            return CheckFailure{ kind: .UnsortedList, list: .Modules, record: record };
        }
    }
    return null;
}

pub fn testEqualBytesEmptyAndFind()! {
    let tbl = MiniStringTable.init(std.testing.allocator);
    std.testing.expect(tbl.isEmpty())?;
    std.testing.expectEqual(@as(StringId?, null), tbl.find(""))?;

    const name = tbl.intern("name")?;
    const other = tbl.intern("other")?;
    std.testing.expect(!name.eql(other))?;
    std.testing.expect(tbl.intern("name")?.eql(name))?;
    std.testing.expectEqual(@as(usize, 2), tbl.len())?;
    std.testing.expectEqualStrings("name", tbl.get(name))?;
    std.testing.expectEqualStrings("other", tbl.get(other))?;
    std.testing.expectEqual(MiniStringTable.hashOf("name"), tbl.hash(name))?;

    let empty_tbl = MiniStringTable.init(std.testing.allocator);
    const empty = empty_tbl.intern("")?;
    const next = empty_tbl.intern("next")?;
    std.testing.expectEqualStrings("", empty_tbl.get(empty))?;
    std.testing.expectEqualStrings("next", empty_tbl.get(next))?;
    std.testing.expect(empty_tbl.find("") != null)?;
    std.testing.expectEqual(@as(StringId?, null), empty_tbl.find("y"))?;
}

pub fn testIdsSurviveGrowthAndBackToBackBytes()! {
    const allocator = std.testing.allocator;
    let tbl = MiniStringTable.init(allocator);
    let fmt_buf: [64]u8 = undefined;
    let i: usize = 0;
    while (i < 128) : (i += 1) {
        const s = std.fmt.bufPrint(fmt_buf[0..], "string {d}", .{ i })?;
        const id = tbl.intern(s)?;
        std.testing.expectEqual(@as(u32, @intCast(i)), id.raw)?;
    }
    std.testing.expectEqual(@as(usize, 128), tbl.len())?;

    let packed_tbl = MiniStringTable.init(allocator);
    const items: [5][]const u8 = [ "name", "", "other", "name", "x" ];
    for (s of items) {
        * = packed_tbl.intern(s)?;
    }
    std.testing.expectEqualStrings("nameotherx", packed_tbl.bytes())?;
    std.testing.expectEqual(@as(usize, 10), packed_tbl.byteLen())?;
}

pub fn testSurrogatesCanonicalWtf8AndIllFormed()! {
    const allocator = std.testing.allocator;
    let tbl = MiniStringTable.init(allocator);
    const pair = tbl.intern(SURROGATE_PAIR[0..])?;
    std.testing.expect(pair.eql(tbl.intern(JOINED_PAIR[0..])?))?;
    std.testing.expectEqualSlices(u8, JOINED_PAIR[0..], tbl.get(pair))?;
    std.testing.expectEqual(MiniStringTable.hashOf(JOINED_PAIR[0..]), tbl.hash(pair))?;
    std.testing.expectEqual(@as(usize, 1), tbl.len())?;
    std.testing.expectEqual(@as(StringId?, null), tbl.find(SURROGATE_PAIR[0..]))?;

    const halves: [2][3]u8 = [ HIGH_SURROGATE, LOW_SURROGATE ];
    for (a of halves) {
        for (b of halves) {
            for (c of halves) {
                const combo: [9]u8 = [ a[0], a[1], a[2], b[0], b[1], b[2], c[0], c[1], c[2] ];
                let t = MiniStringTable.init(allocator);
                const cid = t.intern(combo[0..])?;
                std.testing.expect(MiniStringTable.isCanonicalWtf8(t.get(cid)))?;
            }
        }
    }

    const ill_1: [5]u8 = [ 0xED, 0xA0, 0xBD, 0xED, 0xB8 ];
    const ill_2: [1]u8 = [ 0xED ];
    const ill_3: [3]u8 = [ 0x80, 0xC0, 0x80 ];
    const ill_list: [3][]const u8 = [ ill_1[0..], ill_2[0..], ill_3[0..] ];
    for (bad of ill_list) {
        let t = MiniStringTable.init(allocator);
        const bid = t.intern(bad)?;
        std.testing.expectEqualSlices(u8, bad, t.get(bid))?;
    }
}

pub fn testNameClassAndBuiltinNameStored()! {
    let tbl = MiniStringTable.init(std.testing.allocator);
    const l_id = tbl.intern("length")?;
    const z_id = tbl.intern("0")?;
    const x_id = tbl.intern("x")?;
    const nz_id = tbl.intern("-0")?;
    const th_id = tbl.intern("then")?;
    std.testing.expectEqual(NameClass.Length, tbl.nameClass(l_id))?;
    std.testing.expectEqual(NameClass.Index, tbl.nameClass(z_id))?;
    std.testing.expectEqual(NameClass.Ordinary, tbl.nameClass(x_id))?;
    std.testing.expectEqual(NameClass.CanonicalNumericString, tbl.nameClass(nz_id))?;
    std.testing.expectEqual(NameClass.Then, tbl.nameClass(th_id))?;

    const proto = tbl.intern("prototype")?;
    const unknown = tbl.intern("no built-in has this name")?;
    std.testing.expect(tbl.isBuiltinProto(proto))?;
    std.testing.expect(!tbl.isBuiltinProto(unknown))?;
}

pub fn testExportsOrderingByUtf16AndRecordIndex()! {
    let tbl = MiniStringTable.init(std.testing.allocator);
    const id_b = tbl.intern("b")?;
    const id_a = tbl.intern("a")?;
    std.testing.expect(id_a.raw > id_b.raw)?;

    const asc_text: [2]StringId = [ id_a, id_b ];
    std.testing.expectEqual(@as(CheckFailure?, null), checkExportsOrder(&tbl, asc_text[0..], 0))?;

    const asc_id: [2]StringId = [ id_b, id_a ];
    const fail_1 = checkExportsOrder(&tbl, asc_id[0..], 0);
    std.testing.expect(fail_1 != null)?;
    std.testing.expectEqual(InternalErrorKind.UnsortedList, fail_1.?.kind)?;

    const repeated: [2]StringId = [ id_a, id_a ];
    std.testing.expect(checkExportsOrder(&tbl, repeated[0..], 0) != null)?;

    const bmp_hi: [3]u8 = [ 0xEF, 0xBF, 0xBF ];
    const supp_id = tbl.intern(JOINED_PAIR[0..])?;
    const bmp_id = tbl.intern(bmp_hi[0..])?;
    const by_utf16: [2]StringId = [ supp_id, bmp_id ];
    const by_bytes: [2]StringId = [ bmp_id, supp_id ];
    std.testing.expectEqual(@as(CheckFailure?, null), checkExportsOrder(&tbl, by_utf16[0..], 0))?;
    std.testing.expect(checkExportsOrder(&tbl, by_bytes[0..], 0) != null)?;

    const fail_mod1 = checkExportsOrder(&tbl, asc_id[0..], 1);
    std.testing.expect(fail_mod1 != null)?;
    std.testing.expectEqual(@as(u32, 1), fail_mod1.?.record)?;
}
