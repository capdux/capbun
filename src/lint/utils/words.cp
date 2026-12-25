// Source: bun-v1.5.0 src/lint/utils/words.rs | Eco: standalone
//! Tables of words in one string. A `[&str; N]` has a pointer and a length for each word, which is 16 bytes.
//! A `Words` stores only the 2-byte end offset of each word.

/// What words are sorted by.
pub enum SortBy {
    bytes,
    /// The bytes, with ASCII letters in lowercase.
    ascii_lowercase,
}

pub struct WordRange {
    start: usize,
    end: usize,
}

fn asciiLower(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') return b + 32;
    return b;
}

/// `N` words with one separator between them. A word may be empty.
pub fn Words(comptime N: usize): type {
    return struct {
        text: []const u8,
        /// Where each word ends.
        ends: [N]u16,

        /// The words have a space between them. Requires `text` to have `N` words.
        static fn init(text: []const u8): @This() {
            return separatedBy(' ', text);
        }

        static fn separatedBy(separator: u8, text: []const u8): @This() {
            std.debug.assert(text.len <= std.math.maxInt(u16));
            let ends: [N]u16 = [0] ** N;
            let at: usize = 0;
            let count: usize = 0;
            while (at <= text.len) : (at += 1) {
                if (at == text.len || text[at] == separator) {
                    ends[count] = @intCast(at);
                    count += 1;
                }
            }
            std.debug.assert(count == N);
            return @This(){ text: text, ends: ends };
        }

        /// Verifies that every `step`th word sorts before the next one. The lookups of `WordList` rely on that.
        fn sorted(move _, step: usize, by: SortBy): @This() {
            let index: usize = step;
            while (index < N) : (index += step) {
                let a: usize = 0;
                let b: usize = @as(usize, _.ends[index - 1]) + 1;
                if (index > step) {
                    a = @as(usize, _.ends[index - step - 1]) + 1;
                }
                const a_end: usize = @as(usize, _.ends[index - step]);
                const b_end: usize = @as(usize, _.ends[index]);
                while (true) {
                    std.debug.assert(b < b_end);
                    if (a == a_end) break;
                    let x: u8 = _.text[a];
                    let y: u8 = _.text[b];
                    if (by == .ascii_lowercase) {
                        x = asciiLower(x);
                        y = asciiLower(y);
                    }
                    std.debug.assert(x <= y);
                    if (x < y) break;
                    a += 1;
                    b += 1;
                }
            }
            return _;
        }

        fn list(*_): WordList {
            return WordList{ text: _.text, ends: _.ends[0..N] };
        }
    };
}

/// The words of a `Words`, whatever their number.
pub struct WordList {
    text: []const u8,
    ends: []const u16,

    fn range(index: usize): WordRange? {
        if (index >= _.ends.len) return null;
        const start: usize = if (index == 0) 0 else @as(usize, _.ends[index - 1]) + 1;
        const end: usize = @as(usize, _.ends[index]);
        return WordRange{ start: start, end: end };
    }

    fn get(index: usize): ([]const u8)? {
        if (r := _.range(index)) {
            if (r.start <= r.end && r.end <= _.text.len) {
                return _.text[r.start..r.end];
            }
        }
        return null;
    }

    /// Looks at every `step`th word for `word`. They're sorted by what `fold_ascii` makes of their bytes.
    fn search(step: usize, word: []const u8, fold_ascii: bool): usize? {
        if (step == 0) return null;
        let low: usize = 0;
        let high: usize = _.ends.len / step;
        while (low < high) {
            const middle = low + (high - low) / 2;
            const found = _.get(middle * step) ?? return null;
            const min_len = @min(found.len, word.len);
            let ord: std.math.Order = std.math.order(found.len, word.len);
            let i: usize = 0;
            while (i < min_len) : (i += 1) {
                const a = found[i];
                const b = word[i];
                if (a != b) {
                    const fa = if (fold_ascii) asciiLower(a) else a;
                    const fb = if (fold_ascii) asciiLower(b) else b;
                    if (fa != fb) {
                        ord = std.math.order(fa, fb);
                        break;
                    }
                }
            }
            if (ord == .eq) return middle * step;
            if (ord == .lt) {
                low = middle + 1;
            } else {
                high = middle;
            }
        }
        return null;
    }

    /// The word that equals `word` but for the case of ASCII letters. For words that are sorted without regard to it.
    fn findIgnoringAsciiCase(word: []const u8): ([]const u8)? {
        if (idx := _.search(1, word, true)) {
            return _.get(idx);
        }
        return null;
    }

    /// The word after `key`. For keys and values in turn, sorted by key.
    fn valueOf(key: []const u8): ([]const u8)? {
        if (idx := _.search(2, key, false)) {
            return _.get(idx + 1);
        }
        return null;
    }
}
