// Source: bun-v1.5.0 src/aot/ir/name_class.rs | Eco: standalone

import gen from "./generated.cp";

pub const NameClass = gen.NameClass;

const MAX_ARRAY_INDEX: u64 = @as(u64, std.math.maxInt(u32)) - 1;
const MAX_EXACT_INTEGER_DIGITS: usize = 15;
const MAX_CANONICAL_NUMERIC_STRING_LENGTH: usize = 32;

pub struct ClassifiedWord {
    word: string,
    kind: NameClass,
}

pub struct WordSplit {
    word: string,
    rest: string,
}

const CLASSIFIED_WORD_COUNT: usize = countClassifiedWords();
const CLASSIFIED_WORDS: [CLASSIFIED_WORD_COUNT]ClassifiedWord = collectClassifiedWords();
const MAX_WORD_LENGTH: usize = longestWordLength();

pub fn classifyName(text: []const u8): NameClass {
    if (text.len == 0) return .Ordinary;
    if (std.mem.eql(u8, text, "0")) return .Index;
    if (std.mem.eql(u8, text, "-0") ||
        std.mem.eql(u8, text, "Infinity") ||
        std.mem.eql(u8, text, "-Infinity") ||
        std.mem.eql(u8, text, "NaN"))
    {
        return .CanonicalNumericString;
    }
    const first = text[0];
    if ((first >= '0' && first <= '9') || first == '-') {
        if (val := parseExactInteger(text)) {
            if (val <= MAX_ARRAY_INDEX) return .Index;
            return .CanonicalNumericString;
        }
        if (isCanonicalNumericString(text)) return .CanonicalNumericString;
        return .Ordinary;
    }
    return classifyWord(text);
}

fn parseExactInteger(text: []const u8): u64? {
    if (text.len == 0 || text.len > MAX_EXACT_INTEGER_DIGITS || text[0] == '0') {
        return null;
    }
    let value: u64 = 0;
    for (digit of text) {
        if (digit < '0' || digit > '9') return null;
        value = value * 10 + @as(u64, digit - '0');
    }
    return value;
}

fn isCanonicalNumericString(text: []const u8): bool {
    if (text.len > MAX_CANONICAL_NUMERIC_STRING_LENGTH) return false;
    const number = std.fmt.parseFloat(f64, text) catch return false;
    let buf: [64]u8 = undefined;
    const formatted = std.fmt.bufPrint(&buf, "{d}", .{ number }) catch return false;
    return std.mem.eql(u8, formatted, text);
}

fn classifyWord(text: []const u8): NameClass {
    if (text.len > MAX_WORD_LENGTH) return .Ordinary;
    for (entry of CLASSIFIED_WORDS) {
        if (std.mem.eql(u8, entry.word, text)) return entry.kind;
    }
    return .Ordinary;
}

fn splitFirstWord(words: string): WordSplit? {
    let start: usize = 0;
    while (start < words.len && words[start] == ' ') : (start += 1) {}
    let end = start;
    while (end < words.len && words[end] != ' ') : (end += 1) {}
    if (start == end) return null;
    return WordSplit{
        word: words[start..end],
        rest: words[end..],
    };
}

fn countClassifiedWords(): usize {
    let count: usize = 0;
    let class_index: usize = 0;
    while (class_index < NameClass.COUNT) : (class_index += 1) {
        let words = NameClass.ALL[class_index].words();
        while (split := splitFirstWord(words)) {
            count += 1;
            words = split.rest;
        }
    }
    return count;
}

fn collectClassifiedWords(): [CLASSIFIED_WORD_COUNT]ClassifiedWord {
    let classified: [CLASSIFIED_WORD_COUNT]ClassifiedWord = undefined;
    let count: usize = 0;
    let class_index: usize = 0;
    while (class_index < NameClass.COUNT) : (class_index += 1) {
        const kind = NameClass.ALL[class_index];
        let words = kind.words();
        while (split := splitFirstWord(words)) {
            classified[count] = ClassifiedWord{ word: split.word, kind: kind };
            count += 1;
            words = split.rest;
        }
    }
    return classified;
}

fn longestWordLength(): usize {
    let longest: usize = 0;
    let idx: usize = 0;
    while (idx < CLASSIFIED_WORD_COUNT) : (idx += 1) {
        const length = CLASSIFIED_WORDS[idx].word.len;
        if (length > longest) longest = length;
    }
    return longest;
}
