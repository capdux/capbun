// Source: bun-v1.5.0 src/aot/ir/wtf8/tests.rs | Eco: decouple

const HIGH_SURROGATE: []const u8 = "\xED\xA0\xBD";
const LOW_SURROGATE: []const u8 = "\xED\xB8\x80";
const SURROGATE_PAIR: []const u8 = "\xED\xA0\xBD\xED\xB8\x80";
const JOINED_PAIR: []const u8 = "\xF0\x9F\x98\x80";
const JOINED_CODE_POINT: u32 = 0x1F600;

pub struct DecodedCodePoint {
    cp: u32,
    len: usize,
}

pub struct SurrogatePairHit {
    offset: usize,
    cp: u32,
}

pub fn decodeWtf8CodePoint(bytes: []const u8): DecodedCodePoint? {
    if (bytes.len == 0) return null;
    const b0 = bytes[0];
    if (b0 < 0x80) return DecodedCodePoint{ cp: b0, len: 1 };
    if (b0 >= 0xC2 && b0 <= 0xDF) {
        if (bytes.len < 2) return null;
        const b1 = bytes[1];
        if ((b1 & 0xC0) != 0x80) return null;
        return DecodedCodePoint{ cp: ((@as(u32, b0 & 0x1F)) << 6) | @as(u32, b1 & 0x3F), len: 2 };
    }
    if (b0 >= 0xE0 && b0 <= 0xEF) {
        if (bytes.len < 3) return null;
        const b1 = bytes[1];
        const b2 = bytes[2];
        if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80) return null;
        if (b0 == 0xE0 && b1 < 0xA0) return null;
        const cp = ((@as(u32, b0 & 0x0F)) << 12) | ((@as(u32, b1 & 0x3F)) << 6) | @as(u32, b2 & 0x3F);
        return DecodedCodePoint{ cp: cp, len: 3 };
    }
    if (b0 >= 0xF0 && b0 <= 0xF4) {
        if (bytes.len < 4) return null;
        const b1 = bytes[1];
        const b2 = bytes[2];
        const b3 = bytes[3];
        if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80 || (b3 & 0xC0) != 0x80) return null;
        if (b0 == 0xF0 && b1 < 0x90) return null;
        if (b0 == 0xF4 && b1 > 0x8F) return null;
        const cp = ((@as(u32, b0 & 0x07)) << 18) | ((@as(u32, b1 & 0x3F)) << 12) |
            ((@as(u32, b2 & 0x3F)) << 6) | @as(u32, b3 & 0x3F);
        return DecodedCodePoint{ cp: cp, len: 4 };
    }
    return null;
}

pub fn decodeSurrogatePair(bytes: []const u8): u32? {
    if (bytes.len < 6) return null;
    const first = decodeWtf8CodePoint(bytes) ?? return null;
    if (first.len != 3 || first.cp < 0xD800 || first.cp > 0xDBFF) return null;
    const second = decodeWtf8CodePoint(bytes[3..]) ?? return null;
    if (second.len != 3 || second.cp < 0xDC00 || second.cp > 0xDFFF) return null;
    return 0x10000 + ((first.cp - 0xD800) << 10) + (second.cp - 0xDC00);
}

pub fn findSurrogatePair(bytes: []const u8, start: usize): SurrogatePairHit? {
    let i = start;
    while (i + 6 <= bytes.len) : (i += 1) {
        if (bytes[i] == 0xED) {
            if (cp := decodeSurrogatePair(bytes[i..])) {
                return SurrogatePairHit{ offset: i, cp: cp };
            }
        }
    }
    return null;
}

pub fn isCanonicalWtf8(bytes: []const u8): bool {
    let i: usize = 0;
    let prev_high = false;
    while (i < bytes.len) {
        const d = decodeWtf8CodePoint(bytes[i..]) ?? return false;
        const is_high = d.cp >= 0xD800 && d.cp <= 0xDBFF;
        const is_low = d.cp >= 0xDC00 && d.cp <= 0xDFFF;
        if (prev_high && is_low) return false;
        prev_high = is_high;
        i += d.len;
    }
    return true;
}

pub fn joinSurrogatePairsInto(out: *std.array_list.Managed(u8), bytes: []const u8): bool! {
    const first = findSurrogatePair(bytes, 0) ?? return false;
    out.clearRetainingCapacity();
    let cursor: usize = 0;
    let hit: SurrogatePairHit? = first;
    while (h := hit) {
        out.appendSlice(bytes[cursor..h.offset])?;
        let enc: [4]u8 = undefined;
        const n = std.unicode.utf8Encode(@as(u21, @intCast(h.cp)), enc[0..]) catch return error.InvalidCodePoint;
        out.appendSlice(enc[0..n])?;
        cursor = h.offset + 6;
        hit = findSurrogatePair(bytes, cursor);
    }
    out.appendSlice(bytes[cursor..])?;
    return true;
}

fn expectJoined(allocator: std.mem.Allocator, written: []const u8, expected: []const u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    defer out.deinit();
    const did_join = joinSurrogatePairsInto(*out, written)?;
    std.testing.expect(did_join)?;
    std.testing.expectEqualStrings(expected, out.items)?;
}

fn expectNothingToJoin(allocator: std.mem.Allocator, written: []const u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    defer out.deinit();
    const did_join = joinSurrogatePairsInto(*out, written)?;
    std.testing.expect(!did_join)?;
}

pub fn testFirstAndLastSupplementaryCodePointsJoin(allocator: std.mem.Allocator)! {
    expectJoined(allocator, "\xED\xA0\x80\xED\xB0\x80", "\xF0\x90\x80\x80")?;
    expectJoined(allocator, "\xED\xAF\xBF\xED\xBF\xBF", "\xF4\x8F\xBF\xBF")?;
}

pub fn testEveryPairAndLongPaddingJoin(allocator: std.mem.Allocator)! {
    const written = "a" ++ SURROGATE_PAIR ++ "\xED\x95\x9C" ++ SURROGATE_PAIR ++ SURROGATE_PAIR ++ "z";
    const expected = "a" ++ JOINED_PAIR ++ "\xED\x95\x9C" ++ JOINED_PAIR ++ JOINED_PAIR ++ "z";
    expectJoined(allocator, written, expected)?;

    const pad: [100]u8 = @splat('p');
    let long_in = std.array_list.Managed(u8).init(allocator);
    defer long_in.deinit();
    long_in.appendSlice(pad[0..])?;
    long_in.appendSlice(SURROGATE_PAIR)?;
    long_in.appendSlice(pad[0..])?;

    let long_exp = std.array_list.Managed(u8).init(allocator);
    defer long_exp.deinit();
    long_exp.appendSlice(pad[0..])?;
    long_exp.appendSlice(JOINED_PAIR)?;
    long_exp.appendSlice(pad[0..])?;
    expectJoined(allocator, long_in.items, long_exp.items)?;
}

pub fn testUnpairedAdjacentStrayAndTruncated(allocator: std.mem.Allocator)! {
    expectNothingToJoin(allocator, HIGH_SURROGATE)?;
    expectNothingToJoin(allocator, LOW_SURROGATE)?;
    expectNothingToJoin(allocator, LOW_SURROGATE ++ HIGH_SURROGATE)?;
    expectNothingToJoin(allocator, HIGH_SURROGATE ++ HIGH_SURROGATE)?;
    expectNothingToJoin(allocator, LOW_SURROGATE ++ LOW_SURROGATE)?;
    expectNothingToJoin(allocator, HIGH_SURROGATE ++ "-" ++ LOW_SURROGATE)?;

    expectJoined(allocator, HIGH_SURROGATE ++ SURROGATE_PAIR, HIGH_SURROGATE ++ JOINED_PAIR)?;
    expectJoined(allocator, SURROGATE_PAIR ++ LOW_SURROGATE, JOINED_PAIR ++ LOW_SURROGATE)?;
    expectJoined(allocator, "\xED" ++ SURROGATE_PAIR, "\xED" ++ JOINED_PAIR)?;

    expectNothingToJoin(allocator, "\xED\xA0\xBD\xED\xB8")?;
    expectNothingToJoin(allocator, "\xED\xA0\xBD\xED\xB8A")?;
    expectNothingToJoin(allocator, "\xED\xA0A\xED\xB8\x80")?;
    expectNothingToJoin(allocator, "")?;
    expectNothingToJoin(allocator, "plain")?;
    expectNothingToJoin(allocator, "\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80")?;
}

pub fn testJoinedTextIsCanonicalAndSearchOffset(allocator: std.mem.Allocator)! {
    const halves: [2][]const u8 = [ HIGH_SURROGATE, LOW_SURROGATE ];
    let joined = std.array_list.Managed(u8).init(allocator);
    defer joined.deinit();
    for (a of halves) {
        for (b of halves) {
            for (c of halves) {
                let buf = std.array_list.Managed(u8).init(allocator);
                defer buf.deinit();
                buf.appendSlice(a)?;
                buf.appendSlice(b)?;
                buf.appendSlice(c)?;
                if (joinSurrogatePairsInto(*joined, buf.items)?) {
                    std.testing.expect(!isCanonicalWtf8(buf.items))?;
                    std.testing.expect(isCanonicalWtf8(joined.items))?;
                } else {
                    std.testing.expect(isCanonicalWtf8(buf.items))?;
                }
            }
        }
    }

    const text = "a" ++ HIGH_SURROGATE ++ "b" ++ SURROGATE_PAIR ++ SURROGATE_PAIR;
    const h0 = findSurrogatePair(text, 0) ?? return error.ExpectedPair;
    std.testing.expectEqual(@as(usize, 5), h0.offset)?;
    std.testing.expectEqual(JOINED_CODE_POINT, h0.cp)?;
    const h1 = findSurrogatePair(text, 5) ?? return error.ExpectedPair;
    std.testing.expectEqual(@as(usize, 5), h1.offset)?;
    const h2 = findSurrogatePair(text, 6) ?? return error.ExpectedPair;
    std.testing.expectEqual(@as(usize, 11), h2.offset)?;
    std.testing.expect(findSurrogatePair(text, 12) == null)?;
    std.testing.expect(findSurrogatePair(text, text.len) == null)?;
}

pub fn testDecodePairCodePointsSurrogatesAndCanonical()! {
    std.testing.expectEqual(@as(u32?, JOINED_CODE_POINT), decodeSurrogatePair(SURROGATE_PAIR))?;
    std.testing.expect(decodeSurrogatePair(HIGH_SURROGATE) == null)?;
    std.testing.expect(decodeSurrogatePair(LOW_SURROGATE ++ HIGH_SURROGATE) == null)?;
    std.testing.expect(decodeSurrogatePair("") == null)?;

    const valid_samples: [6][]const u8 = [ "\x00", "a", "\xC2\x80", "\xE0\xA0\x80", "\xF0\x90\x80\x80", HIGH_SURROGATE ];
    const valid_cps: [6]u32 = [ 0, 0x61, 0x80, 0x800, 0x10000, 0xD83D ];
    const valid_lens: [6]usize = [ 1, 1, 2, 3, 4, 3 ];
    let i: usize = 0;
    while (i < valid_samples.len) : (i += 1) {
        const d = decodeWtf8CodePoint(valid_samples[i]) ?? return error.ExpectedDecode;
        std.testing.expectEqual(valid_cps[i], d.cp)?;
        std.testing.expectEqual(valid_lens[i], d.len)?;
    }

    const ill_formed: [10][]const u8 = [
        "", "\x80", "\xC0\x80", "\xE0\x80\x80", "\xF0\x80\x80\x80",
        "\xC3", "\xE2\x82", "\xF4\x90\x80\x80", "\xF5\x80\x80\x80", "\xFF",
    ];
    for (bad of ill_formed) {
        std.testing.expect(decodeWtf8CodePoint(bad) == null)?;
        std.testing.expect(!isCanonicalWtf8(bad))?;
    }

    const canonical: [7][]const u8 = [
        "", "ascii", "\x00\x7F", "\xC3\xA9", HIGH_SURROGATE, LOW_SURROGATE,
        "\xED\xB8\x80\xED\xA0\xBD",
    ];
    for (ok of canonical) {
        std.testing.expect(isCanonicalWtf8(ok))?;
    }
    std.testing.expect(!isCanonicalWtf8(SURROGATE_PAIR))?;
    std.testing.expect(!isCanonicalWtf8("a" ++ SURROGATE_PAIR ++ "z"))?;
}
