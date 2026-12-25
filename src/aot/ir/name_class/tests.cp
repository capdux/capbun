// Source: bun-v1.5.0 src/aot/ir/name_class/tests.rs | Eco: decouple

import nc from "../name_class.cp";

pub const NameClass = nc.NameClass;

pub struct ColumnWord {
    kind: NameClass,
    word: []const u8,
}

fn assertClass(expected: NameClass, texts: []const []const u8)! {
    for (text of texts) {
        std.testing.expectEqual(expected, nc.classifyName(text))?;
    }
}

fn splitFirstWordLocal(words: []const u8): ([2][]const u8)? {
    let start: usize = 0;
    while (start < words.len && words[start] == ' ') : (start += 1) {}
    if (start == words.len) return null;
    let end = start;
    while (end < words.len && words[end] != ' ') : (end += 1) {}
    return [ words[start..end], words[end..] ];
}

fn parseExactIntegerLocal(text: []const u8): u64? {
    if (text.len == 0 || text.len > 15) return null;
    if (text.len > 1 && text[0] == '0') return null;
    let value: u64 = 0;
    for (ch of text) {
        if (ch < '0' || ch > '9') return null;
        value = value * 10 + @as(u64, ch - '0');
    }
    return value;
}

pub fn testArrayIndexes()! {
    const texts: [4][]const u8 = [ "0", "7", "10", "4294967294" ];
    assertClass(.Index, texts[0..])?;
}

pub fn testCanonicalNumericStrings()! {
    const texts: [11][]const u8 = [
        "4294967295",
        "999999999999999",
        "1000000000000000",
        "9007199254740992",
        "-1",
        "1.5",
        "1e+21",
        "-0",
        "NaN",
        "Infinity",
        "-Infinity",
    ];
    assertClass(.CanonicalNumericString, texts[0..])?;
}

pub fn testNoncanonicalNumericTextsAreOrdinary()! {
    const texts: [16][]const u8 = [
        "",
        "00",
        "01",
        "1.0",
        "+1",
        "1e3",
        "1e21",
        ".5",
        "-",
        "-00",
        "-NaN",
        "inf",
        "-inf",
        "Infinit",
        "9007199254740993",
        "1234567890123456789012345678901234567890",
    ];
    assertClass(.Ordinary, texts[0..])?;
}

pub fn testInvalidUtf8IsOrdinary()! {
    const b1: [2]u8 = [ '1', 0xff ];
    const b2: [2]u8 = [ '-', 0xff ];
    const b3: [1]u8 = [ 0xff ];
    std.testing.expectEqual(NameClass.Ordinary, nc.classifyName(b1[0..]))?;
    std.testing.expectEqual(NameClass.Ordinary, nc.classifyName(b2[0..]))?;
    std.testing.expectEqual(NameClass.Ordinary, nc.classifyName(b3[0..]))?;
}

pub fn testEveryWordOfColumnHasItsClass()! {
    let word_count: usize = 0;
    for (kind of NameClass.ALL) {
        let rest = kind.words();
        while (pair := splitFirstWordLocal(rest)) {
            const word = pair[0];
            rest = pair[1];
            std.testing.expectEqual(kind, nc.classifyName(word))?;
            word_count += 1;
        }
    }
    std.testing.expect(word_count > 0)?;
}

pub fn testWordWithOtherCaseOrSuffixIsOrdinary()! {
    const texts: [6][]const u8 = [ "Length", "lengths", "then ", " then", "toJson", "NaNs" ];
    assertClass(.Ordinary, texts[0..])?;
    let buf: [64]u8 = undefined;
    for (kind of NameClass.ALL) {
        let rest = kind.words();
        while (pair := splitFirstWordLocal(rest)) {
            const word = pair[0];
            rest = pair[1];
            const suffixed = std.fmt.bufPrint(buf[0..], "{s}s", .{ word })?;
            std.testing.expectEqual(NameClass.Ordinary, nc.classifyName(suffixed))?;
            if (word.len > 1) {
                std.testing.expectEqual(NameClass.Ordinary, nc.classifyName(word[1..]))?;
            }
        }
    }
}

pub fn testLongestWordIsWithinLimit()! {
    let longest_len: usize = 0;
    let longest_word: []const u8 = "";
    let longest_kind: NameClass = .Ordinary;
    for (kind of NameClass.ALL) {
        let rest = kind.words();
        while (pair := splitFirstWordLocal(rest)) {
            const word = pair[0];
            rest = pair[1];
            if (word.len > longest_len) {
                longest_len = word.len;
                longest_word = word;
                longest_kind = kind;
            }
        }
    }
    std.testing.expect(longest_len > 0)?;
    std.testing.expectEqual(longest_kind, nc.classifyName(longest_word))?;
    let over_buf: [64]u8 = undefined;
    let i: usize = 0;
    while (i < over_buf.len) : (i += 1) {
        over_buf[i] = 'a';
    }
    std.testing.expectEqual(NameClass.Ordinary, nc.classifyName(over_buf[0 .. longest_len + 1]))?;
}

pub fn testWordsAreSplitAtRunsOfSpaces()! {
    std.testing.expect(splitFirstWordLocal("") == null)?;
    std.testing.expect(splitFirstWordLocal("  ") == null)?;
    if (p1 := splitFirstWordLocal("then")) {
        std.testing.expectEqualStrings("then", p1[0])?;
        std.testing.expectEqualStrings("", p1[1])?;
    } else return error.ExpectedWord;
    if (p2 := splitFirstWordLocal("call apply")) {
        std.testing.expectEqualStrings("call", p2[0])?;
        std.testing.expectEqualStrings(" apply", p2[1])?;
    } else return error.ExpectedWord;
    if (p3 := splitFirstWordLocal("  bind  ")) {
        std.testing.expectEqualStrings("bind", p3[0])?;
        std.testing.expectEqualStrings("  ", p3[1])?;
    } else return error.ExpectedWord;
}

pub fn testExactIntegersHaveAtMost15Digits()! {
    std.testing.expectEqual(@as(u64?, 1), parseExactIntegerLocal("1"))?;
    std.testing.expectEqual(@as(u64?, 4_294_967_295), parseExactIntegerLocal("4294967295"))?;
    std.testing.expectEqual(@as(u64?, 999_999_999_999_999), parseExactIntegerLocal("999999999999999"))?;
    std.testing.expect(parseExactIntegerLocal("1000000000000000") == null)?;
    std.testing.expect(parseExactIntegerLocal("01") == null)?;
    std.testing.expect(parseExactIntegerLocal("-1") == null)?;
    std.testing.expect(parseExactIntegerLocal("1.5") == null)?;
}
