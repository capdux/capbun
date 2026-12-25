// Source: bun-v1.5.0 src/text_diff/tokens.rs | Eco: standalone
import std from "std";
import bun from "bun";
import * as vec_mod from "./vec.cp";
import * as core_mod from "./core.cp";
import * as bit_rows_mod from "./bit_rows.cp";
import * as lines_mod from "./lines.cp";

const DiffVec = vec_mod.DiffVec;
const CodeUnits = vec_mod.CodeUnits;
const Hunk = core_mod.Hunk;
const Edit = core_mod.Edit;
const Interner = core_mod.Interner;
const EMPTY = core_mod.EMPTY;
const MAX_LEN = core_mod.MAX_LEN;
const Matches = bit_rows_mod.Matches;
const Lines = lines_mod.Lines;
const Followed = lines_mod.Followed;

/// ECMAScript WhiteSpace + LineTerminator (25 code points matching `\s` and `String.prototype.trim`).
pub fn isJsWhitespace(cp: u32): bool {
    return switch (cp) {
        0x09..=0x0D, 0x20, 0xA0, 0x1680, 0x2000..=0x200A, 0x2028, 0x2029, 0x202F, 0x205F, 0x3000, 0xFEFF => true,
        else => false,
    };
}

/// Trims leading and trailing ECMAScript whitespace from a `CodeUnits` slice.
pub fn trimSlice(s: CodeUnits): CodeUnits {
    let lo: usize = 0;
    let hi: usize = s.len();
    while (lo < hi && isJsWhitespace(@as(u32, s.at(lo)))) : (lo += 1) {}
    while (hi > lo && isJsWhitespace(@as(u32, s.at(hi - 1)))) : (hi -= 1) {}
    return s.sub(lo, hi);
}

fn isHighSurrogate(unit: u16): bool {
    return (unit & 0xFC00) == 0xD800;
}

fn isLowSurrogate(unit: u16): bool {
    return (unit & 0xFC00) == 0xDC00;
}

fn countPairsUtf16(s: []const u16): usize {
    if (s.len < 2) return 0;
    let total: usize = 0;
    let i: usize = 0;
    while (i + 1 < s.len) : (i += 1) {
        if (isHighSurrogate(s[i]) && isLowSurrogate(s[i + 1])) {
            total += 1;
        }
    }
    return total;
}

fn divCeil(a: usize, b: usize): usize {
    if (a == 0) return 0;
    return (a - 1) / b + 1;
}

fn absDiff(a: usize, b: usize): usize {
    return if (a >= b) a - b else b - a;
}

fn nextPow2Clamp(n: usize, lo: usize, hi: usize): usize {
    if (n <= lo) return lo;
    if (n >= hi) return hi;
    const p = std.math.ceilPowerOfTwo(usize, n) catch hi;
    return @min(p, hi);
}

// ───────────────────────────── Word classification ─────────────────────────────

enum WordClass {
    none,
    word,
    hangul,
    space,
    cr,
    lf,
    high_surrogate,
    low_surrogate,
    other,
}

struct ClassPair {
    cls: WordClass,
    next: WordClass,
}

fn classWithNext(c: WordClass): ClassPair {
    const nxt: WordClass = switch (c) {
        .word => .word,
        .hangul => .hangul,
        .space => .space,
        .cr => .lf,
        .high_surrogate => .low_surrogate,
        .lf, .low_surrogate, .other, .none => .none,
    };
    return ClassPair{ cls: c, next: nxt };
}

fn classOfLatin1(unit: u32): WordClass {
    return switch (unit) {
        0x0A => .lf,
        0x0D => .cr,
        0xD7, 0xF7 => .other,
        0x30..=0x39, 0x41..=0x5A, 0x5F, 0x61..=0x7A => .word,
        0xAA, 0xAD, 0xB5, 0xBA, 0xC0..=0xD6, 0xD8..=0xF6, 0xF8..=0xFF => .word,
        else => if (isJsWhitespace(unit)) WordClass.space else WordClass.other,
    };
}

fn classByRange(unit: u32): WordClass? {
    if (unit == 0x2C7 || (unit >= 0x2D8 && unit <= 0x2DD) || unit == 0x387 || (unit >= 0x2190 && unit <= 0x2BFF)) {
        return WordClass.other;
    }
    if ((unit >= 0x1100 && unit <= 0x11FF) || (unit >= 0x3130 && unit <= 0x318F) || (unit >= 0xAC00 && unit <= 0xD7FF) ||
        (unit >= 0xA960 && unit <= 0xA97F) || (unit >= 0xFFA0 && unit <= 0xFFDC))
    {
        return WordClass.hangul;
    }
    return switch (unit) {
        0x100..=0x2FF, 0x400..=0x47F => WordClass.word,
        0xE00..=0xEFF, 0x1000..=0x109F, 0x1780..=0x17FF, 0x1950..=0x19FF => WordClass.other,
        0x1A20..=0x1AAF, 0xA9E0..=0xA9FF, 0xAA60..=0xAADF => WordClass.other,
        0x2E80..=0x2FFF, 0x3001..=0xA4CF, 0xE000..=0xFAFF, 0xFF61..=0xFF9F => WordClass.other,
        0xD800..=0xDBFF => WordClass.high_surrogate,
        0xDC00..=0xDFFF => WordClass.low_surrogate,
        0x20D0..=0x20FF, 0xFE00..=0xFE0F => WordClass.other,
        else => null,
    };
}

fn classOfUnit(unit: u32): ClassPair {
    if (unit < 256) {
        return classWithNext(classOfLatin1(unit));
    }
    if (c := classByRange(unit)) {
        return classWithNext(c);
    }
    if (bun.js_lexer.isIdentifierContinue(@as(i32, @intCast(unit)))) {
        return classWithNext(.word);
    }
    if (isJsWhitespace(unit)) {
        return classWithNext(.space);
    }
    return classWithNext(.other);
}

// ───────────────────────────── Split ─────────────────────────────

pub enum Split {
    lines,
    words,
    chars,

    fn end(text: CodeUnits, at: usize): usize {
        const n = text.len();
        if (at >= n) return n;
        switch (_) {
            .lines => return lines_mod.lineEnd(text, at),
            .chars => {
                if (at + 1 < n && isHighSurrogate(text.at(at)) && isLowSurrogate(text.at(at + 1))) {
                    return at + 2;
                }
                return at + 1;
            },
            .words => {
                const first = classOfUnit(@as(u32, text.at(at)));
                let expected = first.next;
                let pos = at + 1;
                while (pos < n && expected != .none) {
                    const pair = classOfUnit(@as(u32, text.at(pos)));
                    if (pair.cls != expected) break;
                    expected = pair.next;
                    pos += 1;
                }
                return pos;
            },
        }
    }

    fn count(text: CodeUnits): usize {
        const n = text.len();
        if (n == 0) return 0;
        switch (_) {
            .lines => return lines_mod.countLines(text),
            .chars => {
                return switch (text) {
                    .latin1 s => s.len,
                    .utf16 s => s.len - countPairsUtf16(s),
                };
            },
            .words => {
                let total: usize = 0;
                let expected = WordClass.none;
                let i: usize = 0;
                while (i < n) : (i += 1) {
                    const pair = classOfUnit(@as(u32, text.at(i)));
                    if (expected != pair.cls) {
                        total += 1;
                    }
                    expected = pair.next;
                }
                return total;
            },
        }
    }

    fn isBoundary(text: CodeUnits, at: usize): bool {
        if (at == 0 || at == text.len()) return true;
        return _.end(text.sub(at - 1, at + 1), 0) == 1;
    }

    fn commonHead(a: CodeUnits, b: CodeUnits): usize {
        let head = vec_mod.commonPrefixUnits(a, b);
        if (_ == .lines && head < @max(a.len(), b.len())) {
            return lines_mod.lineStart(a, head);
        }
        while (head > 0 && !(_.isBoundary(a, head) && _.isBoundary(b, head))) {
            head -= 1;
        }
        return head;
    }

    fn commonTail(a: CodeUnits, b: CodeUnits): usize {
        const tail = vec_mod.commonSuffixUnits(a, b);
        const na = a.len();
        const nb = b.len();
        if (_.isBoundary(a, na - tail) && _.isBoundary(b, nb - tail)) {
            return tail;
        }
        return na - _.end(a, na - tail);
    }

    fn changed(a: CodeUnits, b: CodeUnits): Hunk {
        const head = _.commonHead(a, b);
        const tail = _.commonTail(a.sub(head, a.len()), b.sub(head, b.len()));
        return Hunk{
            a_lo: head,
            a_hi: a.len() - tail,
            b_lo: head,
            b_hi: b.len() - tail,
        };
    }

    fn offsets(text: CodeUnits, start_pos: usize, end_pos: usize): DiffVec<u32> {
        switch (_) {
            .lines => {
                let l = Lines.init(text, start_pos, end_pos);
                return l.offsets();
            },
            .chars => {
                let char_out = DiffVec<u32>.withCapacity(16);
                char_out.push(@intCast(start_pos));
                let at = start_pos;
                while (at < end_pos) {
                    at = _.end(text, at);
                    if (at > end_pos) at = end_pos;
                    char_out.push(@intCast(at));
                }
                return move char_out;
            },
            .words => {
                const span = end_pos - start_pos;
                let word_out = DiffVec<u32>.withCapacity(@min(span, @as(usize, 256)) + 16);
                let expected = WordClass.none;
                let at = start_pos;
                while (at < end_pos) : (at += 1) {
                    const pair = classOfUnit(@as(u32, text.at(at)));
                    if (expected != pair.cls) {
                        word_out.push(@intCast(at));
                    }
                    expected = pair.next;
                }
                word_out.push(@intCast(end_pos));
                return move word_out;
            },
        }
    }
}

// ───────────────────────────── Case folding ─────────────────────────────

fn isLatin1Upper(unit: u8): bool {
    return (unit >= 'A' && unit <= 'Z') || (unit >= 0xC0 && unit <= 0xD6) || (unit >= 0xD8 && unit <= 0xDE);
}

fn pushLowercaseLatin1(text: []const u8, out: *DiffVec<u8>) {
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const b = text[i];
        out.push(if (isLatin1Upper(b)) b | 0x20 else b);
    }
}

fn isCasedGreekOrLetter(u: u16): bool {
    if ((u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z')) return true;
    if ((u >= 0xC0 && u <= 0xFF) && u != 0xD7 && u != 0xF7) return true;
    if (u >= 0x0370 && u <= 0x03FF) return true;
    return false;
}

fn lowerBmpUnit(u: u16): u16 {
    if (u < 128) {
        return if (u >= 'A' && u <= 'Z') u | 0x20 else u;
    }
    if ((u >= 0xC0 && u <= 0xD6) || (u >= 0xD8 && u <= 0xDE)) {
        return u | 0x20;
    }
    // Latin Extended-A
    if (u >= 0x0100 && u <= 0x012E && (u & 1) == 0) return u + 1;
    if (u >= 0x0132 && u <= 0x0136 && (u & 1) == 0) return u + 1;
    if (u >= 0x0139 && u <= 0x0147 && (u & 1) == 1) return u + 1;
    if (u >= 0x014A && u <= 0x0176 && (u & 1) == 0) return u + 1;
    if (u == 0x0178) return 0x00FF;
    if (u >= 0x0179 && u <= 0x017D && (u & 1) == 1) return u + 1;
    // Greek & Coptic
    if (u >= 0x0391 && u <= 0x03A1) return u + 0x20;
    if (u >= 0x03A3 && u <= 0x03AB) return u + 0x20;
    if (u == 0x0386) return 0x03AC;
    if (u >= 0x0388 && u <= 0x038A) return u + 0x25;
    if (u == 0x038C) return 0x03CC;
    if (u == 0x038E || u == 0x038F) return u + 0x3F;
    // Cyrillic
    if (u >= 0x0400 && u <= 0x040F) return u + 0x50;
    if (u >= 0x0410 && u <= 0x042F) return u + 0x20;
    // Kelvin sign U+212A -> 'k'
    if (u == 0x212A) return 'k';
    // Fullwidth Latin
    if (u >= 0xFF21 && u <= 0xFF3A) return u + 0x20;
    return u;
}

fn pushLowercaseUtf16(text: []const u16, out: *DiffVec<u16>) {
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const u = text[i];
        if (u == 0xD801 && i + 1 < text.len) {
            const lo = text[i + 1];
            // Deseret (U+10400..U+10427) & Osage (U+104B0..U+104D3)
            if ((lo >= 0xDC00 && lo <= 0xDC27) || (lo >= 0xDCB0 && lo <= 0xDCD3)) {
                out.push(u);
                out.push(lo + 0x28);
                i += 1;
                continue;
            }
        }
        if (u == 0x0130) {
            // U+0130 LATIN CAPITAL LETTER I WITH DOT ABOVE -> 'i' + U+0307
            out.push('i');
            out.push(0x0307);
        } else if (u == 0x03A3) {
            // Greek capital sigma: final sigma ς (0x03C2) if preceded by cased letter and not followed by one
            const has_prev = (i > 0) && isCasedGreekOrLetter(text[i - 1]);
            const has_next = (i + 1 < text.len) && isCasedGreekOrLetter(text[i + 1]);
            out.push(if (has_prev && !has_next) @as(u16, 0x03C2) else @as(u16, 0x03C3));
        } else {
            out.push(lowerBmpUnit(u));
        }
    }
}

struct LoweredText {
    is_latin1: bool,
    latin1_buf: DiffVec<u8>,
    utf16_buf: DiffVec<u16>,
    ends: DiffVec<u32>,

    fn asCodeUnits(): CodeUnits {
        if (_.is_latin1) {
            return CodeUnits{ latin1: _.latin1_buf.slice() };
        }
        return CodeUnits{ utf16: _.utf16_buf.slice() };
    }
}

fn lowercaseByOffsets(text: CodeUnits, offsets: []const u32): LoweredText {
    switch (text) {
        .latin1 s => {
            let ends_l1 = DiffVec<u32>.withCapacity(offsets.len);
            ends_l1.push(0);
            const span = @as(usize, offsets[offsets.len - 1] - offsets[0]);
            let buf_l1 = DiffVec<u8>.withCapacity(span);
            let i: usize = 0;
            while (i + 1 < offsets.len) : (i += 1) {
                const lo = @as(usize, offsets[i]);
                const hi = @as(usize, offsets[i + 1]);
                pushLowercaseLatin1(s[lo..hi], *buf_l1);
                ends_l1.push(@intCast(buf_l1.len_val));
            }
            return LoweredText{
                is_latin1: true,
                latin1_buf: move buf_l1,
                utf16_buf: DiffVec<u16>.init(),
                ends: move ends_l1,
            };
        },
        .utf16 s => {
            let ends_u16 = DiffVec<u32>.withCapacity(offsets.len);
            ends_u16.push(0);
            const span = @as(usize, offsets[offsets.len - 1] - offsets[0]);
            let buf_u16 = DiffVec<u16>.withCapacity(span);
            let i: usize = 0;
            while (i + 1 < offsets.len) : (i += 1) {
                const lo = @as(usize, offsets[i]);
                const hi = @as(usize, offsets[i + 1]);
                pushLowercaseUtf16(s[lo..hi], *buf_u16);
                ends_u16.push(@intCast(buf_u16.len_val));
            }
            return LoweredText{
                is_latin1: false,
                latin1_buf: DiffVec<u8>.init(),
                utf16_buf: move buf_u16,
                ends: move ends_u16,
            };
        },
    }
}

// ───────────────────────────── stripTrailingCr ─────────────────────────────

/// `text.replaceAll("\r\n", "\n")`. Returns `null` if there is no `\r`.
pub fn stripTrailingCrLatin1(text: []const u8): DiffVec<u8>? {
    if (std.mem.indexOfScalar(u8, text, '\r') == null) return null;
    let out_l1 = DiffVec<u8>.withCapacity(text.len);
    let pos: usize = 0;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        if (text[i] == '\n' && i > pos && text[i - 1] == '\r') {
            out_l1.appendSlice(text[pos..i - 1]);
            pos = i;
        }
    }
    out_l1.appendSlice(text[pos..text.len]);
    return move out_l1;
}

/// `text.replaceAll("\r\n", "\n")` for UTF-16. Returns `null` if there is no `\r`.
pub fn stripTrailingCrUtf16(text: []const u16): DiffVec<u16>? {
    if (std.mem.indexOfScalar(u16, text, 0x0D) == null) return null;
    let out_u16 = DiffVec<u16>.withCapacity(text.len);
    let pos: usize = 0;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        if (text[i] == 0x0A && i > pos && text[i - 1] == 0x0D) {
            out_u16.appendSlice(text[pos..i - 1]);
            pos = i;
        }
    }
    out_u16.appendSlice(text[pos..text.len]);
    return move out_u16;
}

// ───────────────────────────── Token IDs & Interner wrapper ─────────────────────────────

struct PointSlot {
    point: u32 = 0,
    id: u32 = EMPTY,
}

struct TokenIds {
    points: DiffVec<PointSlot>,
    hashed: Interner,

    static fn init(split: Split, tokens: usize, units: usize): TokenIds {
        let pts_len: usize = 0;
        let hash_cap: usize = 0;
        if (split == .lines) {
            pts_len = 0;
            hash_cap = @min(tokens, units / 4);
        } else {
            pts_len = nextPow2Clamp(tokens / 4, 128, @as(usize, 1) << 16);
            hash_cap = @min(tokens, @as(usize, 1024));
        }
        let points = DiffVec<PointSlot>.withFilled(pts_len, PointSlot{ point: 0, id: EMPTY });
        let hashed = Interner.withCapacity(hash_cap);
        return TokenIds{
            points: move points,
            hashed: move hashed,
        };
    }

    fn singlePointKey(token: CodeUnits): u32? {
        const n = token.len();
        if (n == 1) return @as(u32, token.at(0));
        if (n == 2) {
            const hi = token.at(0);
            if (isHighSurrogate(hi)) {
                return (@as(u32, hi) << 10) + @as(u32, token.at(1));
            }
        }
        return null;
    }

    fn intern(*_, token: CodeUnits): u32 {
        if (_.points.len() > 0) {
            if (pt := _.singlePointKey(token)) {
                const idx = @as(usize, pt) & (_.points.len() - 1);
                const slot = _.points.get(idx);
                if (slot.id == EMPTY) {
                    const next_id = _.hashed.pushNew(token);
                    _.points.set(idx, PointSlot{ point: pt, id: next_id });
                    return next_id;
                }
                if (slot.point == pt) {
                    return slot.id;
                }
            }
        }
        return _.hashed.intern(token);
    }

    fn find(token: CodeUnits): u32? {
        if (_.points.len_val > 0) {
            if (pt := _.singlePointKey(token)) {
                const idx = @as(usize, pt) & (_.points.len_val - 1);
                const slot = _.points.get(idx);
                if (slot.id == EMPTY) return null;
                if (slot.point == pt) return slot.id;
            }
        }
        return _.hashed.find(token);
    }

    fn distinct(): usize {
        return _.hashed.count();
    }
}

// ───────────────────────────── O(NP) search & q-gram filter ─────────────────────────────

const SHORT_LIMIT: usize = 1024;
const ROW_WORK: usize = 80_000_000;
const ROW_WORK_PER_TOKEN: usize = 32;
const SEARCH_WORK: usize = 70_000_000;
const SEARCH_WORK_PER_TOKEN: usize = 16;
const FIRST_WORK_PER_TOKEN: usize = 8;

const GRAMS: [5]usize = [2, 4, 6, 8, 16];
const MAX_SLOTS: usize = 1 << 20;
const GRAM_BASE: u64 = 0x9E37_79B9_7F4A_7C15;

fn powWrapping(base_in: u64, exp_in: u32): u64 {
    let result: u64 = 1;
    let b = base_in;
    let e = exp_in;
    while (e > 0) {
        if ((e & 1) != 0) result = result *% b;
        b = b *% b;
        e >>= 1;
    }
    return result;
}

struct Grams {
    prefixes: [32]u64,
    end: usize,

    static fn init(): Grams {
        const z: [32]u64 = @splat(@as(u64, 0));
        return Grams{ prefixes: z, end: 0 };
    }

    fn push(*_, token: u32) {
        const shifted = _.prefixes[_.end % 32] *% GRAM_BASE;
        _.end += 1;
        _.prefixes[_.end % 32] = shifted +% (@as(u64, token) + 1);
    }

    fn last(length: usize, shift: u64): u64 {
        const before = _.prefixes[(_.end -% length) % 32];
        const gram = _.prefixes[_.end % 32] -% (before *% shift);
        return gram *% GRAM_BASE;
    }
}

fn readUntilFurtherThan(a: []const u32, b: []const u32, edits: usize): usize? {
    if (a.len / GRAMS[0] <= edits) return null;
    const max_deleted = (edits + a.len - b.len) / 2;
    const max_inserted = edits - max_deleted;
    const shifts: [5]u64 = [
        powWrapping(GRAM_BASE, 2),
        powWrapping(GRAM_BASE, 4),
        powWrapping(GRAM_BASE, 6),
        powWrapping(GRAM_BASE, 8),
        powWrapping(GRAM_BASE, 16),
    ];

    const slots_raw = 4 * GRAMS.len * (edits + 1);
    const slots = nextPow2Clamp(slots_raw, 16, MAX_SLOTS);
    const shift_bits: u6 = @intCast(64 - @as(usize, @ctz(slots)));
    let last_end = DiffVec<u32>.withFilled(slots, 0);
    let in_a = Grams.init();
    let in_b = Grams.init();
    let found: usize = 0;
    let since_found: usize = 0;

    let ai: usize = 0;
    while (ai < a.len) : (ai += 1) {
        in_a.push(a[ai]);
        since_found += 1;
        const b_target = @min(b.len, in_a.end + max_inserted);
        while (in_b.end < b_target) {
            in_b.push(b[in_b.end]);
            let gi: usize = 0;
            while (gi < GRAMS.len) : (gi += 1) {
                const h = in_b.last(GRAMS[gi], shifts[gi]);
                last_end.set(@as(usize, @intCast(h >> shift_bits)), @intCast(in_b.end));
            }
        }
        let longest: usize = GRAMS.len;
        let gi = GRAMS.len;
        while (gi > 0) {
            gi -= 1;
            if (GRAMS[gi] <= since_found) {
                longest = gi;
                break;
            }
        }
        if (longest == GRAMS.len) continue;
        const h_a = in_a.last(GRAMS[longest], shifts[longest]);
        const end = @as(usize, last_end.get(@as(usize, @intCast(h_a >> shift_bits))));
        if (end == 0 || end + max_deleted < in_a.end) {
            found += 1;
            since_found = 0;
            if (found > edits) return in_a.end;
        }
    }
    return null;
}

fn editsWithin(difference: usize, work: usize): usize {
    const disc = (difference *| difference) +| (4 *| work);
    const pairs = (@as(usize, std.math.sqrt(disc)) -| difference) / 2;
    return difference + 2 * pairs;
}

struct Trace {
    words: DiffVec<u64>,
    bits: usize,

    static fn init(): Trace {
        return Trace{ words: DiffVec<u64>.init(), bits: 0 };
    }

    fn push(*_, word_in: u64, count: usize) {
        const shift_l: u6 = @intCast(64 - count);
        const word = word_in << shift_l;
        const used = _.bits % 64;
        _.bits += count;
        if (_.words.len() > 0 && used > 0) {
            const last_idx = _.words.len() - 1;
            const shift_r: u6 = @intCast(used);
            _.words.set(last_idx, _.words.get(last_idx) | (word >> shift_r));
            if (used + count > 64) {
                const shift_rem: u6 = @intCast(64 - used);
                _.words.push(word << shift_rem);
            }
        } else {
            _.words.push(word);
        }
    }

    fn backtrack(deleted: usize, inserted: usize): DiffVec<bool> {
        let below: isize = @intCast(deleted);
        let above: isize = @intCast(inserted);
        let k: isize = 0;
        let start: isize = @as(isize, @intCast(_.bits)) - (below + above + 1);
        const total = deleted + inserted;
        let bt_script = DiffVec<bool>.withCapacity(total);
        let step: usize = 0;
        while (step < total) : (step += 1) {
            const offset = if (k < 0) k else above - k;
            const at: usize = @intCast(start + below + offset);
            const bit_shift: u6 = @intCast(at % 64);
            const is_ins = (((_.words.get(at / 64) << bit_shift) >> 63) == 1);
            if (k != 0 && is_ins == (k < 0)) {
                below -= 1;
                above -= 1;
                start -= below + above + 1;
            }
            k += if (is_ins) @as(isize, 1) else @as(isize, -1);
            bt_script.push(is_ins);
        }
        return move bt_script;
    }
}

struct WorkBudget {
    left: isize,
    refilled: bool,
    a: []const u32,
    b: []const u32,
    distinct: usize,
    max_edits: usize,
    first: usize,
    has_rows: bool,
    matches: Matches?,
    rows_cost: usize,
    is_too_far: bool,

    fn spend(*_, steps: isize): bool {
        _.left -= steps;
        if (_.left >= 0) return true;
        return _.refill();
    }

    fn refill(*_): bool {
        if (_.refilled) return false;
        _.refilled = true;
        let m = Matches.build(_.b, _.distinct);
        const c = m.cost(_.a);
        const tokens = _.a.len + _.b.len;
        const allow_rows = c <= ROW_WORK + ROW_WORK_PER_TOKEN * tokens;
        const more: usize = if (allow_rows) (c / 3) -| _.first else (SEARCH_WORK + SEARCH_WORK_PER_TOKEN * tokens) -| _.first;
        const least: usize = if (more > 0) m.leastEdits(_.a) else 0;
        if (least > _.max_edits) {
            _.is_too_far = true;
            return false;
        }
        if (allow_rows) {
            _.has_rows = true;
            _.rows_cost = c;
            _.matches = move m;
        }
        const reach = @min(editsWithin(absDiff(_.a.len, _.b.len), _.first + more), _.max_edits);
        if (more > 0 && (least <= reach || _.max_edits < _.a.len / GRAMS[0])) {
            if (read := readUntilFurtherThan(_.a, _.b, reach)) {
                if (reach == _.max_edits) {
                    _.is_too_far = true;
                } else if ((_.max_edits *| read) < reach * _.a.len) {
                    if (readUntilFurtherThan(_.a, _.b, _.max_edits) != null) {
                        _.is_too_far = true;
                    }
                }
                return false;
            }
        }
        if (least > reach) return false;
        _.left += @as(isize, @intCast(more));
        return _.left >= 0;
    }
}

fn sweepRun(
    a: []const u32,
    b: []const u32,
    work: *WorkBudget,
    trace: *Trace,
    furthest: []u32,
    last_in: u32,
    k_in: isize,
    direction: isize,
): u32? {
    let last = last_in;
    let k = k_in;
    let pos: usize = 0;
    while (pos < furthest.len) {
        const chunk_len = @min(@as(usize, 64), furthest.len - pos);
        let word: u64 = 0;
        let j: usize = 0;
        while (j < chunk_len) : (j += 1) {
            const nxt = furthest[pos + j];
            const below = if (direction > 0) last else nxt;
            const above = if (direction > 0) nxt else last;
            last = if (above > below + 1) above else below + 1;
            const not_above: u64 = if (last != above) 1 else 0;
            word = ((word << 1) | 1) - not_above;
            const x = @as(usize, last - 1);
            const y_signed = @as(isize, @intCast(x)) - k;
            if (x < a.len && y_signed >= 0) {
                const y: usize = @intCast(y_signed);
                if (y < b.len && a[x] == b[y]) {
                    const matches = core_mod.commonPrefixU32(a[x..], b[y..]);
                    if (!work.spend(@intCast(matches))) return null;
                    last += @as(u32, @intCast(matches));
                }
            }
            furthest[pos + j] = last;
            k += direction;
        }
        trace.push(word, chunk_len);
        pos += chunk_len;
    }
    return last;
}

union(enum) SearchOutcome {
    found: DiffVec<bool>,
    too_far: void,
    out_of_work: void,
}

fn searchOnp(a_full: []const u32, b_full: []const u32, max_edits: usize, work: *WorkBudget): SearchOutcome {
    const difference = absDiff(a_full.len, b_full.len);
    if (max_edits < difference) return SearchOutcome{ too_far: {} };
    const spare = max_edits - difference;
    const head = core_mod.commonPrefixU32(a_full, b_full);
    const a = a_full[head..];
    const b = b_full[head..];
    const max_pairs = @min(spare / 2, @min(a.len, b.len));
    const goal: isize = @as(isize, @intCast(a.len)) - @as(isize, @intCast(b.len));

    const diag_below = a.len -| b.len;
    const diag_above = b.len -| a.len;
    let from_below = DiffVec<u32>.withFilled(diag_below + 64, 0);
    from_below.truncate(diag_below);
    let from_above = DiffVec<u32>.withFilled(diag_above + 64, 0);
    from_above.truncate(diag_above);

    let trace = Trace.init();
    let pair: usize = 0;
    while (pair <= max_pairs) : (pair += 1) {
        const deleted = from_below.len();
        const inserted = from_above.len();
        if (!work.spend(@intCast(deleted + inserted + 1))) {
            return SearchOutcome{ out_of_work: {} };
        }
        const below_opt = sweepRun(a, b, work, *trace, from_below.sliceMut(), 0, -@as(isize, @intCast(inserted)), 1);
        let below: u32 = 0;
        if (v_below := below_opt) {
            below = v_below;
        } else {
            return SearchOutcome{ out_of_work: {} };
        }
        const above_opt = sweepRun(a, b, work, *trace, from_above.sliceMut(), 0, @as(isize, @intCast(deleted)), -1);
        let above: u32 = 0;
        if (v_above := above_opt) {
            above = v_above;
        } else {
            return SearchOutcome{ out_of_work: {} };
        }
        let goal_arr: [1]u32 = [above];
        const end_opt = sweepRun(a, b, work, *trace, goal_arr[0..1], below, goal, 1);
        let end: u32 = 0;
        if (v_end := end_opt) {
            end = v_end;
        } else {
            return SearchOutcome{ out_of_work: {} };
        }
        if (@as(usize, end) > a.len) {
            let found_script = trace.backtrack(deleted, inserted);
            return SearchOutcome{ found: move found_script };
        }
        from_below.push(end);
        from_above.push(end);
    }
    return SearchOutcome{ too_far: {} };
}

fn markFromScript(edit_script: []const bool, a: []const u32, b: []const u32, changed_a: []bool, changed_b: []bool) {
    let x: usize = 0;
    let y: usize = 0;
    let i = edit_script.len;
    while (i > 0) {
        i -= 1;
        const matches = core_mod.commonPrefixU32(a[x..], b[y..]);
        x += matches;
        y += matches;
        if (edit_script[i]) {
            changed_b[y] = true;
            y += 1;
        } else {
            changed_a[x] = true;
            x += 1;
        }
    }
}

fn markTokens(
    a: []const u32,
    b: []const u32,
    distinct: usize,
    max_edits: usize,
    changed_a: []bool,
    changed_b: []bool,
) {
    const tokens = a.len + b.len;
    const first = FIRST_WORK_PER_TOKEN * tokens;
    let work = WorkBudget{
        left: @intCast(first),
        refilled: false,
        a: a,
        b: b,
        distinct: distinct,
        max_edits: max_edits,
        first: first,
        has_rows: false,
        matches: null,
        rows_cost: 0,
        is_too_far: false,
    };
    const outcome = searchOnp(a, b, max_edits, *work);
    switch (outcome) {
        .found script => {
            markFromScript(script.slice(), a, b, changed_a, changed_b);
        },
        .out_of_work => {
            if (!work.is_too_far) {
                if (work.has_rows) {
                    if (work.matches != null) {
                        work.matches.?.mark(a, work.rows_cost, max_edits, changed_a, changed_b);
                        return;
                    }
                }
                if (@max(a.len, b.len) < MAX_LEN) {
                    core_mod.searchBounded(a, b, changed_a, changed_b);
                    return;
                }
            }
            @memset(changed_a, true);
            @memset(changed_b, true);
        },
        .too_far => {
            @memset(changed_a, true);
            @memset(changed_b, true);
        },
    }
}

/// Diffs two dense token ID slices (`< distinct`) with exact `max_edits` cutoff.
pub fn diffIds(a: []const u32, b: []const u32, distinct: usize, max_edits: usize): DiffVec<Hunk>? {
    if (absDiff(a.len, b.len) > max_edits) return null;
    const b_words = divCeil(b.len, 64);
    let id_hunks: DiffVec<Hunk> = if (a.len + distinct > SHORT_LIMIT || b_words > 4)
        core_mod.diffSharedTokens(a, b, distinct, max_edits, markTokens)
    else if (b_words <= 1)
        bit_rows_mod.diffShort(1, a, b, distinct)
    else if (b_words == 2)
        bit_rows_mod.diffShort(2, a, b, distinct)
    else
        bit_rows_mod.diffShort(4, a, b, distinct);

    let total_edits: usize = 0;
    let i: usize = 0;
    while (i < id_hunks.len_val) : (i += 1) {
        const h = id_hunks.get(i);
        total_edits += h.deleted() + h.inserted();
    }
    if (total_edits > max_edits) return null;
    return move id_hunks;
}

// ───────────────────────────── High-level text diffing ─────────────────────────────

pub struct Ignore {
    case: bool = false,
    whitespace: bool = false,

    fn trim(token: CodeUnits): CodeUnits {
        return if (_.whitespace) trimSlice(token) else token;
    }
}

fn partOfTail(ids_a_len: usize, ids_b_len: usize, tokens: usize): usize {
    const part = tokens + 1024;
    if ((ids_a_len + part) *| divCeil(ids_b_len + part, 64) > ROW_WORK) {
        return std.math.maxInt(usize);
    }
    return part;
}

fn makeEditsFromOffsets(
    hunks_in: []const Hunk,
    head: usize,
    before: usize,
    has_offsets: bool,
    offs_a: []const u32,
    offs_b: []const u32,
): DiffVec<Edit> {
    let edits_out = DiffVec<Edit>.withCapacity(hunks_in.len);
    let i: usize = 0;
    while (i < hunks_in.len) : (i += 1) {
        const h = hunks_in[i];
        const ua_lo = if (has_offsets) @as(usize, offs_a[h.a_lo]) else head + h.a_lo;
        const ua_hi = if (has_offsets) @as(usize, offs_a[h.a_hi]) else head + h.a_hi;
        const ub_lo = if (has_offsets) @as(usize, offs_b[h.b_lo]) else head + h.b_lo;
        const ub_hi = if (has_offsets) @as(usize, offs_b[h.b_hi]) else head + h.b_hi;
        edits_out.push(Edit{
            units: Hunk{ a_lo: ua_lo, a_hi: ua_hi, b_lo: ub_lo, b_hi: ub_hi },
            tokens: Hunk{
                a_lo: before + h.a_lo,
                a_hi: before + h.a_hi,
                b_lo: before + h.b_lo,
                b_hi: before + h.b_hi,
            },
        });
    }
    return move edits_out;
}

fn isSingleUnitRange(text: CodeUnits, head: usize, end: usize): bool {
    return switch (text) {
        .latin1 => true,
        .utf16 s => countPairsUtf16(s[head..end]) == 0,
    };
}

fn internAllFromOffsets(
    interner: *TokenIds,
    text: CodeUnits,
    head: usize,
    end_pos: usize,
    has_offsets: bool,
    offs: []const u32,
): DiffVec<u32> {
    if (has_offsets) {
        const count = if (offs.len > 0) offs.len - 1 else 0;
        let ids_off = DiffVec<u32>.withCapacity(count + 8);
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const lo = @as(usize, offs[i]);
            const hi = @as(usize, offs[i + 1]);
            ids_off.push(interner.intern(text.sub(lo, hi)));
        }
        return move ids_off;
    }
    const count = end_pos - head;
    let ids_unit = DiffVec<u32>.withCapacity(count + 8);
    let pos = head;
    while (pos < end_pos) : (pos += 1) {
        ids_unit.push(interner.intern(text.sub(pos, pos + 1)));
    }
    return move ids_unit;
}

fn diffTextExact(split: Split, a: CodeUnits, b: CodeUnits, max_edits: usize): DiffVec<Edit>? {
    const ch = split.changed(a, b);
    const head = ch.a_lo;
    const end_a = ch.a_hi;
    const end_b = ch.b_hi;
    if (end_a == head && end_b == head) {
        let empty_edits = DiffVec<Edit>.init();
        return move empty_edits;
    }

    let has_offsets = false;
    let offs_a = DiffVec<u32>.init();
    let offs_b = DiffVec<u32>.init();

    if (split == .lines) {
        let la = Lines.init(a, head, end_a);
        let lb = Lines.init(b, head, end_b);
        const followed = lines_mod.follow(*la, *lb, max_edits);
        switch (followed) {
            .found fhunks => {
                let starts_a = la.takeStarts();
                let starts_b = lb.takeStarts();
                const before = split.count(a.sub(0, head));
                let res_follow = makeEditsFromOffsets(fhunks.slice(), head, before, true, starts_a.slice(), starts_b.slice());
                return move res_follow;
            },
            .too_far => return null,
            .gave_up => {
                has_offsets = true;
                offs_a = la.offsets();
                offs_b = lb.offsets();
            },
        }
    } else if (split == .chars && isSingleUnitRange(a, head, end_a) && isSingleUnitRange(b, head, end_b)) {
        has_offsets = false;
    } else {
        has_offsets = true;
        offs_a = split.offsets(a, head, end_a);
        offs_b = split.offsets(b, head, end_b);
    }

    const tokens = if (has_offsets) offs_a.len() + offs_b.len() else ch.deleted() + ch.inserted();
    const units = ch.deleted() + ch.inserted();
    let interner = TokenIds.init(split, tokens, units);
    let ids_a = internAllFromOffsets(*interner, a, head, end_a, has_offsets, offs_a.slice());
    let ids_b = internAllFromOffsets(*interner, b, head, end_b, has_offsets, offs_b.slice());

    let at = end_a;
    let part = partOfTail(ids_a.len(), ids_b.len(), tokens);
    while (true) {
        while (at < a.len() && part > 0) {
            const end = split.end(a, at);
            if (id := interner.find(a.sub(at, end))) {
                ids_a.push(id);
                ids_b.push(id);
                if (has_offsets) {
                    offs_a.push(@intCast(end));
                    offs_b.push(@intCast(end - end_a + end_b));
                }
                at = end;
                part -= 1;
            } else {
                break;
            }
        }
        const distinct = interner.distinct();
        if (part > 0 || at == a.len()) {
            const hunks_opt1 = diffIds(ids_a.slice(), ids_b.slice(), distinct, max_edits);
            if (hk1 := hunks_opt1) {
                const before = split.count(a.sub(0, head));
                let res_done = makeEditsFromOffsets(hk1.slice(), head, before, has_offsets, offs_a.slice(), offs_b.slice());
                return move res_done;
            }
            return null;
        }
        const hunks_opt2 = diffIds(ids_a.slice(), ids_b.slice(), distinct, max_edits);
        if (hk2 := hunks_opt2) {
            const done = (hk2.len_val == 0) || (hk2.get(hk2.len_val - 1).a_hi < ids_a.len_val);
            if (done) {
                const before = split.count(a.sub(0, head));
                let res_tail = makeEditsFromOffsets(hk2.slice(), head, before, has_offsets, offs_a.slice(), offs_b.slice());
                return move res_tail;
            }
        } else {
            return null;
        }
        part = std.math.maxInt(usize);
    }
}

fn keyAt(text: CodeUnits, offs: []const u32, idx: usize, ignore: Ignore): CodeUnits {
    const lo = @as(usize, offs[idx]);
    const hi = @as(usize, offs[idx + 1]);
    return ignore.trim(text.sub(lo, hi));
}

fn diffKeys(split: Split, a: CodeUnits, b: CodeUnits, ignore: Ignore, max_edits: usize): DiffVec<Edit>? {
    // Fast path: Latin-1 case-only ignore preserves token positions 1-to-1.
    if (!ignore.whitespace && a.isLatin1() && b.isLatin1()) {
        switch (a) {
            .latin1 sa => {
                switch (b) {
                    .latin1 sb => {
                        let la = DiffVec<u8>.withCapacity(sa.len);
                        let lb = DiffVec<u8>.withCapacity(sb.len);
                        pushLowercaseLatin1(sa, *la);
                        pushLowercaseLatin1(sb, *lb);
                        return diffTextExact(split, CodeUnits{ latin1: la.slice() }, CodeUnits{ latin1: lb.slice() }, max_edits);
                    },
                    .utf16 => {},
                }
            },
            .utf16 => {},
        }
    }

    const ch = split.changed(a, b);
    const head = ch.a_lo;
    const end_a = ch.a_hi;
    const end_b = ch.b_hi;
    let offs_a = split.offsets(a, head, end_a);
    let offs_b = split.offsets(b, head, end_b);

    let lower_a = if (ignore.case) lowercaseByOffsets(a, offs_a.slice()) else LoweredText{
        is_latin1: true,
        latin1_buf: DiffVec<u8>.init(),
        utf16_buf: DiffVec<u16>.init(),
        ends: DiffVec<u32>.init(),
    };
    let lower_b = if (ignore.case) lowercaseByOffsets(b, offs_b.slice()) else LoweredText{
        is_latin1: true,
        latin1_buf: DiffVec<u8>.init(),
        utf16_buf: DiffVec<u16>.init(),
        ends: DiffVec<u32>.init(),
    };

    const key_text_a = if (ignore.case) lower_a.asCodeUnits() else a;
    const key_text_b = if (ignore.case) lower_b.asCodeUnits() else b;
    const key_offs_a = if (ignore.case) lower_a.ends.slice() else offs_a.slice();
    const key_offs_b = if (ignore.case) lower_b.ends.slice() else offs_b.slice();

    const len_a = if (key_offs_a.len > 0) key_offs_a.len - 1 else 0;
    const len_b = if (key_offs_b.len > 0) key_offs_b.len - 1 else 0;

    let same_head: usize = 0;
    while (same_head < len_a && same_head < len_b) {
        const ka = keyAt(key_text_a, key_offs_a, same_head, ignore);
        const kb = keyAt(key_text_b, key_offs_b, same_head, ignore);
        if (!vec_mod.isSameUnits(ka, kb)) break;
        same_head += 1;
    }

    const rem_a = len_a - same_head;
    const rem_b = len_b - same_head;
    let same_tail: usize = 0;
    while (same_tail < rem_a && same_tail < rem_b) {
        const ka = keyAt(key_text_a, key_offs_a, len_a - 1 - same_tail, ignore);
        const kb = keyAt(key_text_b, key_offs_b, len_b - 1 - same_tail, ignore);
        if (!vec_mod.isSameUnits(ka, kb)) break;
        same_tail += 1;
    }

    const count_a = rem_a - same_tail;
    const count_b = rem_b - same_tail;
    const tokens = count_a + count_b + 2;
    const units = ch.deleted() + ch.inserted();
    let interner = TokenIds.init(split, tokens, units);

    let ids_a = DiffVec<u32>.withCapacity(count_a + 8);
    let ids_b = DiffVec<u32>.withCapacity(count_b + 8);
    let i: usize = 0;
    while (i < count_a) : (i += 1) {
        ids_a.push(interner.intern(keyAt(key_text_a, key_offs_a, same_head + i, ignore)));
    }
    i = 0;
    while (i < count_b) : (i += 1) {
        ids_b.push(interner.intern(keyAt(key_text_b, key_offs_b, same_head + i, ignore)));
    }

    let tail_idx = same_head + count_a;
    const tail_end = same_head + rem_a;
    let at = end_a;
    let part = partOfTail(ids_a.len(), ids_b.len(), tokens);
    let extra_ends = DiffVec<usize>.init();
    let tmp_latin1 = DiffVec<u8>.init();
    let tmp_utf16 = DiffVec<u16>.init();

    let final_hunks = DiffVec<Hunk>.init();
    while (true) {
        while (part > 0) {
            let key: CodeUnits = CodeUnits{ latin1: "" };
            if (tail_idx < tail_end) {
                key = keyAt(key_text_a, key_offs_a, tail_idx, ignore);
                tail_idx += 1;
            } else if (at == a.len()) {
                break;
            } else {
                const end = split.end(a, at);
                const tok = a.sub(at, end);
                at = end;
                extra_ends.push(at);
                if (ignore.case) {
                    switch (tok) {
                        .latin1 s => {
                            tmp_latin1.clear();
                            pushLowercaseLatin1(s, *tmp_latin1);
                            key = ignore.trim(CodeUnits{ latin1: tmp_latin1.slice() });
                        },
                        .utf16 s => {
                            tmp_utf16.clear();
                            pushLowercaseUtf16(s, *tmp_utf16);
                            key = ignore.trim(CodeUnits{ utf16: tmp_utf16.slice() });
                        },
                    }
                } else {
                    key = ignore.trim(tok);
                }
            }
            if (id := interner.find(key)) {
                ids_a.push(id);
                ids_b.push(id);
                part -= 1;
            } else {
                break;
            }
        }
        const hunks_opt_k = diffIds(ids_a.slice(), ids_b.slice(), interner.distinct(), max_edits);
        if (hkk := hunks_opt_k) {
            const done_k = (part > 0) || (hkk.len_val == 0) || (hkk.get(hkk.len_val - 1).a_hi < ids_a.len_val);
            if (done_k) {
                final_hunks = move hkk;
                break;
            }
        } else {
            return null;
        }
        part = std.math.maxInt(usize);
    }

    // Build shifted offsets starting at same_head + appended tail ends
    const kept_a = offs_a.len() - same_head;
    let final_offs_a = DiffVec<u32>.withCapacity(kept_a + extra_ends.len());
    final_offs_a.appendSlice(offs_a.slice()[same_head..offs_a.len()]);
    const kept_b = offs_b.len() - same_head;
    let final_offs_b = DiffVec<u32>.withCapacity(kept_b + extra_ends.len());
    final_offs_b.appendSlice(offs_b.slice()[same_head..offs_b.len()]);

    let ei: usize = 0;
    while (ei < extra_ends.len()) : (ei += 1) {
        const end = extra_ends.get(ei);
        final_offs_a.push(@intCast(end));
        final_offs_b.push(@intCast(end - end_a + end_b));
    }

    const before = split.count(a.sub(0, head)) + same_head;
    let res_keys = makeEditsFromOffsets(final_hunks.slice(), head, before, true, final_offs_a.slice(), final_offs_b.slice());
    return move res_keys;
}

/// Diffs two `CodeUnits` texts under the given `Split`, `Ignore`, and exact `max_edits` limit.
/// Returns `null` if more than `max_edits` insertions and deletions are needed.
pub fn diffTextIgnoring(
    split: Split,
    a: CodeUnits,
    b: CodeUnits,
    ignore: Ignore,
    max_edits: usize,
): DiffVec<Edit>? {
    if (!ignore.case && !ignore.whitespace) {
        return diffTextExact(split, a, b, max_edits);
    }
    return diffKeys(split, a, b, ignore, max_edits);
}
