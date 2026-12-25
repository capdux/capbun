// Source: bun-v1.5.0 src/runtime/cli/pm_diff_unseen.rs | Eco: standalone

//! Characters that a terminal does not draw, or obeys.

pub struct RangeU32 {
    start: u32,
    end: u32,
}

pub struct ByteRange {
    start: usize,
    end: usize,
}

pub struct CodepointSpan {
    point: u32,
    length: usize,
}

pub struct PointBeforeResult {
    point: u32,
    start: usize,
}

pub struct UnseenHit {
    place: ByteRange,
    point: u32,
}

pub enum ControlMode: u8 {
    /// `draw`: `(b < 0x20 && b != '\t') || b == 0x7f`
    Draw = 0,
    /// `count_invisible`: `(b < 0x20 && !(9..=13).contains(b)) || b == 0x7f`
    Count = 1,
}

/// Default_Ignorable_Code_Point without the bidirectional controls, a blank, and more format characters.
const INVISIBLE: [19]RangeU32 = [
    RangeU32{ start: 0xad, end: 0xad },
    RangeU32{ start: 0x34f, end: 0x34f },
    RangeU32{ start: 0x61c, end: 0x61c },
    RangeU32{ start: 0x115f, end: 0x1160 },
    RangeU32{ start: 0x17b4, end: 0x17b5 },
    RangeU32{ start: 0x180b, end: 0x180f },
    RangeU32{ start: 0x200b, end: 0x200f },
    RangeU32{ start: 0x2060, end: 0x2065 },
    RangeU32{ start: 0x206a, end: 0x206f },
    RangeU32{ start: 0x2800, end: 0x2800 },
    RangeU32{ start: 0x3164, end: 0x3164 },
    RangeU32{ start: 0xfe00, end: 0xfe0f },
    RangeU32{ start: 0xfeff, end: 0xfeff },
    RangeU32{ start: 0xffa0, end: 0xffa0 },
    RangeU32{ start: 0xfff0, end: 0xfffc },
    RangeU32{ start: 0x13430, end: 0x1343f },
    RangeU32{ start: 0x1bca0, end: 0x1bca3 },
    RangeU32{ start: 0x1d173, end: 0x1d17a },
    RangeU32{ start: 0xe0000, end: 0xe0fff },
];

/// Extended_Pictographic of Unicode 17, roughly above the BMP.
const EMOJI: [96]RangeU32 = [
    RangeU32{ start: 0xa9, end: 0xa9 },
    RangeU32{ start: 0xae, end: 0xae },
    RangeU32{ start: 0x203c, end: 0x203c },
    RangeU32{ start: 0x2049, end: 0x2049 },
    RangeU32{ start: 0x2122, end: 0x2122 },
    RangeU32{ start: 0x2139, end: 0x2139 },
    RangeU32{ start: 0x2194, end: 0x2199 },
    RangeU32{ start: 0x21a9, end: 0x21aa },
    RangeU32{ start: 0x231a, end: 0x231b },
    RangeU32{ start: 0x2328, end: 0x2328 },
    RangeU32{ start: 0x23cf, end: 0x23cf },
    RangeU32{ start: 0x23e9, end: 0x23f3 },
    RangeU32{ start: 0x23f8, end: 0x23fa },
    RangeU32{ start: 0x24c2, end: 0x24c2 },
    RangeU32{ start: 0x25aa, end: 0x25ab },
    RangeU32{ start: 0x25b6, end: 0x25b6 },
    RangeU32{ start: 0x25c0, end: 0x25c0 },
    RangeU32{ start: 0x25fb, end: 0x25fe },
    RangeU32{ start: 0x2600, end: 0x2604 },
    RangeU32{ start: 0x260e, end: 0x260e },
    RangeU32{ start: 0x2611, end: 0x2611 },
    RangeU32{ start: 0x2614, end: 0x2615 },
    RangeU32{ start: 0x2618, end: 0x2618 },
    RangeU32{ start: 0x261d, end: 0x261d },
    RangeU32{ start: 0x2620, end: 0x2620 },
    RangeU32{ start: 0x2622, end: 0x2623 },
    RangeU32{ start: 0x2626, end: 0x2626 },
    RangeU32{ start: 0x262a, end: 0x262a },
    RangeU32{ start: 0x262e, end: 0x262f },
    RangeU32{ start: 0x2638, end: 0x263a },
    RangeU32{ start: 0x2640, end: 0x2640 },
    RangeU32{ start: 0x2642, end: 0x2642 },
    RangeU32{ start: 0x2648, end: 0x2653 },
    RangeU32{ start: 0x265f, end: 0x2660 },
    RangeU32{ start: 0x2663, end: 0x2663 },
    RangeU32{ start: 0x2665, end: 0x2666 },
    RangeU32{ start: 0x2668, end: 0x2668 },
    RangeU32{ start: 0x267b, end: 0x267b },
    RangeU32{ start: 0x267e, end: 0x267f },
    RangeU32{ start: 0x2692, end: 0x2697 },
    RangeU32{ start: 0x2699, end: 0x2699 },
    RangeU32{ start: 0x269b, end: 0x269c },
    RangeU32{ start: 0x26a0, end: 0x26a1 },
    RangeU32{ start: 0x26a7, end: 0x26a7 },
    RangeU32{ start: 0x26aa, end: 0x26ab },
    RangeU32{ start: 0x26b0, end: 0x26b1 },
    RangeU32{ start: 0x26bd, end: 0x26be },
    RangeU32{ start: 0x26c4, end: 0x26c5 },
    RangeU32{ start: 0x26c8, end: 0x26c8 },
    RangeU32{ start: 0x26ce, end: 0x26cf },
    RangeU32{ start: 0x26d1, end: 0x26d1 },
    RangeU32{ start: 0x26d3, end: 0x26d4 },
    RangeU32{ start: 0x26e9, end: 0x26ea },
    RangeU32{ start: 0x26f0, end: 0x26f5 },
    RangeU32{ start: 0x26f7, end: 0x26fa },
    RangeU32{ start: 0x26fd, end: 0x26fd },
    RangeU32{ start: 0x2702, end: 0x2702 },
    RangeU32{ start: 0x2705, end: 0x2705 },
    RangeU32{ start: 0x2708, end: 0x270d },
    RangeU32{ start: 0x270f, end: 0x270f },
    RangeU32{ start: 0x2712, end: 0x2712 },
    RangeU32{ start: 0x2714, end: 0x2714 },
    RangeU32{ start: 0x2716, end: 0x2716 },
    RangeU32{ start: 0x271d, end: 0x271d },
    RangeU32{ start: 0x2721, end: 0x2721 },
    RangeU32{ start: 0x2728, end: 0x2728 },
    RangeU32{ start: 0x2733, end: 0x2734 },
    RangeU32{ start: 0x2744, end: 0x2744 },
    RangeU32{ start: 0x2747, end: 0x2747 },
    RangeU32{ start: 0x274c, end: 0x274c },
    RangeU32{ start: 0x274e, end: 0x274e },
    RangeU32{ start: 0x2753, end: 0x2755 },
    RangeU32{ start: 0x2757, end: 0x2757 },
    RangeU32{ start: 0x2763, end: 0x2764 },
    RangeU32{ start: 0x2795, end: 0x2797 },
    RangeU32{ start: 0x27a1, end: 0x27a1 },
    RangeU32{ start: 0x27b0, end: 0x27b0 },
    RangeU32{ start: 0x27bf, end: 0x27bf },
    RangeU32{ start: 0x2934, end: 0x2935 },
    RangeU32{ start: 0x2b05, end: 0x2b07 },
    RangeU32{ start: 0x2b1b, end: 0x2b1c },
    RangeU32{ start: 0x2b50, end: 0x2b50 },
    RangeU32{ start: 0x2b55, end: 0x2b55 },
    RangeU32{ start: 0x3030, end: 0x3030 },
    RangeU32{ start: 0x303d, end: 0x303d },
    RangeU32{ start: 0x3297, end: 0x3297 },
    RangeU32{ start: 0x3299, end: 0x3299 },
    RangeU32{ start: 0x1f004, end: 0x1f004 },
    RangeU32{ start: 0x1f0cf, end: 0x1f0cf },
    RangeU32{ start: 0x1f170, end: 0x1f19a },
    RangeU32{ start: 0x1f201, end: 0x1f251 },
    RangeU32{ start: 0x1f300, end: 0x1f64f },
    RangeU32{ start: 0x1f680, end: 0x1f6ff },
    RangeU32{ start: 0x1f7e0, end: 0x1f7f0 },
    RangeU32{ start: 0x1f90c, end: 0x1f9ff },
    RangeU32{ start: 0x1fa70, end: 0x1faff },
];

/// Canonical_Combining_Class=Virama up to U+1BFF.
const VIRAMA: [22]RangeU32 = [
    RangeU32{ start: 0x94d, end: 0x94d },
    RangeU32{ start: 0x9cd, end: 0x9cd },
    RangeU32{ start: 0xa4d, end: 0xa4d },
    RangeU32{ start: 0xacd, end: 0xacd },
    RangeU32{ start: 0xb4d, end: 0xb4d },
    RangeU32{ start: 0xbcd, end: 0xbcd },
    RangeU32{ start: 0xc4d, end: 0xc4d },
    RangeU32{ start: 0xccd, end: 0xccd },
    RangeU32{ start: 0xd3b, end: 0xd3c },
    RangeU32{ start: 0xd4d, end: 0xd4d },
    RangeU32{ start: 0xdca, end: 0xdca },
    RangeU32{ start: 0xe3a, end: 0xe3a },
    RangeU32{ start: 0xeba, end: 0xeba },
    RangeU32{ start: 0xf84, end: 0xf84 },
    RangeU32{ start: 0x1039, end: 0x103a },
    RangeU32{ start: 0x1714, end: 0x1715 },
    RangeU32{ start: 0x1734, end: 0x1734 },
    RangeU32{ start: 0x17d2, end: 0x17d2 },
    RangeU32{ start: 0x1a60, end: 0x1a60 },
    RangeU32{ start: 0x1b44, end: 0x1b44 },
    RangeU32{ start: 0x1baa, end: 0x1bab },
    RangeU32{ start: 0x1bf2, end: 0x1bf3 },
];

/// Joining_Type=D in the Arabic block.
const JOINS_NEXT: [16]RangeU32 = [
    RangeU32{ start: 0x620, end: 0x620 },
    RangeU32{ start: 0x626, end: 0x626 },
    RangeU32{ start: 0x628, end: 0x628 },
    RangeU32{ start: 0x62a, end: 0x62e },
    RangeU32{ start: 0x633, end: 0x63f },
    RangeU32{ start: 0x641, end: 0x647 },
    RangeU32{ start: 0x649, end: 0x64a },
    RangeU32{ start: 0x66e, end: 0x66f },
    RangeU32{ start: 0x678, end: 0x687 },
    RangeU32{ start: 0x69a, end: 0x6bf },
    RangeU32{ start: 0x6c1, end: 0x6c2 },
    RangeU32{ start: 0x6cc, end: 0x6cc },
    RangeU32{ start: 0x6ce, end: 0x6ce },
    RangeU32{ start: 0x6d0, end: 0x6d1 },
    RangeU32{ start: 0x6fa, end: 0x6fc },
    RangeU32{ start: 0x6ff, end: 0x6ff },
];

/// Joining_Type=D or R in the Arabic block.
const JOINS_PREVIOUS: [10]RangeU32 = [
    RangeU32{ start: 0x620, end: 0x620 },
    RangeU32{ start: 0x622, end: 0x63f },
    RangeU32{ start: 0x641, end: 0x64a },
    RangeU32{ start: 0x66e, end: 0x66f },
    RangeU32{ start: 0x671, end: 0x673 },
    RangeU32{ start: 0x675, end: 0x6d3 },
    RangeU32{ start: 0x6d5, end: 0x6d5 },
    RangeU32{ start: 0x6ee, end: 0x6ef },
    RangeU32{ start: 0x6fa, end: 0x6fc },
    RangeU32{ start: 0x6ff, end: 0x6ff },
];

pub @c {
    fn Bun__PmDiff__allocBytes(cap: usize): ([*]u8!)?;
    fn Bun__PmDiff__reallocBytes(ptr: ([*]u8!)?, old_cap: usize, new_cap: usize): ([*]u8!)?;
    fn Bun__PmDiff__freeBytes(ptr: ([*]u8!)?, cap: usize);
}

/// Owned or borrowed byte slice (`Cow<[u8]>` equivalent) with deterministic RAII cleanup.
pub struct DefangedBytes {
    borrowed_ptr: ([*]const u8!)? = null,
    borrowed_len: usize = 0,
    owned_ptr: ([*]u8!)? = null,
    owned_len: usize = 0,
    owned_cap: usize = 0,
    is_owned: bool = false,

    static fn borrowed(text: []const u8): DefangedBytes {
        return DefangedBytes{
            borrowed_ptr: text.ptr,
            borrowed_len: text.len,
            owned_ptr: null,
            owned_len: 0,
            owned_cap: 0,
            is_owned: false,
        };
    }

    static fn ownedEmpty(): DefangedBytes {
        return DefangedBytes{
            borrowed_ptr: null,
            borrowed_len: 0,
            owned_ptr: null,
            owned_len: 0,
            owned_cap: 0,
            is_owned: true,
        };
    }

    fn asSlice(): []const u8 {
        if (_.is_owned) {
            if (p := _.owned_ptr) {
                if (_.owned_len > 0) {
                    return unsafe { p[0.._.owned_len] };
                }
            }
            return "";
        }
        if (p := _.borrowed_ptr) {
            if (_.borrowed_len > 0) {
                return unsafe { p[0.._.borrowed_len] };
            }
        }
        return "";
    }

    fn ensureCapacity(*_, extra: usize): bool {
        const needed = _.owned_len + extra;
        if (needed <= _.owned_cap) return true;
        let new_cap: usize = if (_.owned_cap == 0) 64 else _.owned_cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        const next = if (p := _.owned_ptr)
            unsafe { Bun__PmDiff__reallocBytes(p, _.owned_cap, new_cap) }
        else
            unsafe { Bun__PmDiff__allocBytes(new_cap) };
        if (next == null) return false;
        _.owned_ptr = next;
        _.owned_cap = new_cap;
        return true;
    }

    fn appendByte(*_, b: u8) {
        if (!_.ensureCapacity(1)) return;
        if (_.owned_ptr != null) {
            let p = _.owned_ptr.?;
            unsafe { p[_.owned_len] = b; }
            _.owned_len += 1;
        }
    }

    fn appendSlice(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        if (!_.ensureCapacity(bytes.len)) return;
        if (_.owned_ptr != null) {
            let p = _.owned_ptr.?;
            let i: usize = 0;
            while (i < bytes.len) : (i += 1) {
                unsafe { p[_.owned_len + i] = bytes[i]; }
            }
            _.owned_len += bytes.len;
        }
    }

    ~init() {
        if (_.is_owned) {
            if (p := _.owned_ptr) {
                unsafe { Bun__PmDiff__freeBytes(p, _.owned_cap); }
                _.owned_ptr = null;
                _.owned_len = 0;
                _.owned_cap = 0;
            }
        }
    }
}

/// Decodes one WTF-8 code point at `start` (matching `bun_core::strings::wtf8_codepoint_at`).
fn wtf8CodepointAt(text: []const u8, start: usize): CodepointSpan {
    if (start >= text.len) {
        return CodepointSpan{ point: 0xFFFF_FFFF, length: 0 };
    }
    const b0 = text[start];
    if (b0 < 0x80) {
        return CodepointSpan{ point: u32(b0), length: 1 };
    }
    if ((b0 & 0xE0) == 0xC0 && start + 1 < text.len) {
        const b1 = text[start + 1];
        if ((b1 & 0xC0) == 0x80) {
            const cp = ((u32(b0 & 0x1F)) << 6) | u32(b1 & 0x3F);
            if (cp >= 0x80) {
                return CodepointSpan{ point: cp, length: 2 };
            }
        }
    } else if ((b0 & 0xF0) == 0xE0 && start + 2 < text.len) {
        const b1 = text[start + 1];
        const b2 = text[start + 2];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
            const cp = ((u32(b0 & 0x0F)) << 12) | ((u32(b1 & 0x3F)) << 6) | u32(b2 & 0x3F);
            if (cp >= 0x800) {
                return CodepointSpan{ point: cp, length: 3 };
            }
        }
    } else if ((b0 & 0xF8) == 0xF0 && start + 3 < text.len) {
        const b1 = text[start + 1];
        const b2 = text[start + 2];
        const b3 = text[start + 3];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
            const cp = ((u32(b0 & 0x07)) << 18) | ((u32(b1 & 0x3F)) << 12) | ((u32(b2 & 0x3F)) << 6) | u32(b3 & 0x3F);
            if (cp >= 0x10000 && cp <= 0x10FFFF) {
                return CodepointSpan{ point: cp, length: 4 };
            }
        }
    }
    return CodepointSpan{ point: 0xFFFD, length: 1 };
}

fn withoutUtf8Bom(text: []const u8): []const u8 {
    if (text.len >= 3 && text[0] == 0xEF && text[1] == 0xBB && text[2] == 0xBF) {
        return text[3..];
    }
    return text;
}

fn commonPrefixLength(a: []const u8, b: []const u8): usize {
    const limit = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < limit && a[i] == b[i]) : (i += 1) {}
    return i;
}

/// `ranges` are in order and have both ends.
fn isIn(ranges: []const RangeU32, point: u32): bool {
    let lo: usize = 0;
    let hi: usize = ranges.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (ranges[mid].end < point) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo < ranges.len && ranges[lo].start <= point;
}

/// The code point that ends at `end`, and where it starts.
fn pointBefore(text: []const u8, end: usize): PointBeforeResult {
    let cont_count: usize = 0;
    let max_back: usize = if (end < 3) end else 3;
    while (cont_count < max_back) {
        const b = text[end - 1 - cont_count];
        if ((b & 0xc0) != 0x80) break;
        cont_count += 1;
    }
    const diff = end - cont_count;
    const start: usize = if (diff > 0) diff - 1 else 0;
    const span = wtf8CodepointAt(text[0..end], start);
    if (start + span.length == end) {
        return PointBeforeResult{ point: span.point, start: start };
    }
    return PointBeforeResult{ point: 0xFFFF_FFFF, start: end };
}

/// If a selector or a joiner changes how its neighbours look. For letters, as in RFC 5892, appendix A.
fn changesShape(point: u32, text: []const u8, place: ByteRange): bool {
    const prev = pointBefore(text, place.start);
    const before = prev.point;
    const start = prev.start;
    const after = wtf8CodepointAt(text, place.end).point;

    if (point == 0xfe0f && after == 0x20e3) {
        if (before == 0x23 || before == 0x2a || (before >= 0x30 && before <= 0x39)) {
            return true;
        }
    }
    if (point == 0xfe0e || point == 0xfe0f) {
        return isIn(EMOJI[0..], before);
    }
    if (isIn(VIRAMA[0..], before)) {
        return true;
    }
    if (point == 0x200c) {
        return isIn(JOINS_NEXT[0..], before) && isIn(JOINS_PREVIOUS[0..], after);
    }
    if (before == 0xfe0f) {
        return isIn(EMOJI[0..], pointBefore(text, start).point) && isIn(EMOJI[0..], after);
    }
    return isIn(EMOJI[0..], before) && isIn(EMOJI[0..], after);
}

fn isUnseen(point: u32, text: []const u8, place: ByteRange): bool {
    if (point <= 0x9f || (point >= 0x2028 && point <= 0x202e) || (point >= 0x2066 && point <= 0x2069)) {
        return true;
    }
    if (point == 0xfe0e || point == 0xfe0f || point == 0x200c || point == 0x200d) {
        return !changesShape(point, text, place);
    }
    return isIn(INVISIBLE[0..], point);
}

fn isControl(b: u8, mode: ControlMode): bool {
    if (mode == ControlMode.Draw) {
        return ((b < 0x20) && (b != '\t')) || (b == 0x7f);
    }
    return ((b < 0x20) && !(b >= 9 && b <= 13)) || (b == 0x7f);
}

/// True for the first bytes of all that `isUnseen` knows outside ASCII, and of little else.
fn mayStart(a: u8, b: u8, c: u8): bool {
    return ((a == 0xc2) && ((b <= 0x9f) || (b == 0xad)))
        || ((a == 0xcd) && (b == 0x8f))
        || ((a == 0xd8) && (b == 0x9c))
        || ((a == 0xe1) && (b == 0x85) && ((c == 0x9f) || (c == 0xa0)))
        || ((a == 0xe1) && (((b == 0x9e) && ((c & 0xfe) == 0xb4)) || ((b == 0xa0) && (c <= 0x8f))))
        || ((a == 0xe2) && (b == 0x80) && (((c >= 0x8b) && (c <= 0x8f)) || ((c >= 0xa8) && (c <= 0xae))))
        || ((a == 0xe2) && (((b == 0x81) && ((c & 0xf0) == 0xa0)) || ((b == 0xa0) && (c == 0x80))))
        || ((a == 0xe3) && (b == 0x85) && (c == 0xa4))
        || ((a == 0xef) && (((b == 0xb8) && (c <= 0x8f)) || ((b == 0xbb) && (c == 0xbf))))
        || ((a == 0xef) && (((b == 0xbe) && (c == 0xa0)) || ((b == 0xbf) && (c <= 0xbc))))
        || ((a == 0xf0) && (((b == 0x9b) && (c == 0xb2)) || ((b == 0x9d) && (c == 0x85))))
        || ((a == 0xf0) && (b == 0x93) && (c == 0x90))
        || ((a == 0xf3) && (b == 0xa0));
}

const BLOCK_SIZE: usize = 64;

/// Block-wise scanner equivalent to `unseen(text, is_control)`.
struct UnseenScanner {
    text: []const u8,
    mode: ControlMode,
    block_from: usize = 0,
    words: [8]u64 = [0; 8],
    word_index: usize = 8,
    current_word: u64 = 0,
    active_from: usize = 0,

    static fn create(text: []const u8, mode: ControlMode): UnseenScanner {
        return UnseenScanner{
            text: text,
            mode: mode,
            block_from: 0,
            words: [0; 8],
            word_index: 8,
            current_word: 0,
            active_from: 0,
        };
    }

    fn loadNextBlock(*_): bool {
        while (_.block_from < _.text.len) {
            const block_start = _.block_from;
            _.block_from += BLOCK_SIZE;
            const rest = _.text[block_start..];

            let padded: [66]u8 = [' '; 66];
            const copy_len = if (rest.len < 66) rest.len else 66;
            let k: usize = 0;
            while (k < copy_len) : (k += 1) {
                padded[k] = rest[k];
            }

            let has_candidate: bool = false;
            k = 0;
            while (k < 66) : (k += 1) {
                const b = padded[k];
                if (isControl(b, _.mode) || b >= 0xc2) {
                    has_candidate = true;
                }
            }
            if (!has_candidate) {
                continue;
            }

            let any_hit: u64 = 0;
            let w: usize = 0;
            while (w < 8) : (w += 1) {
                let word: u64 = 0;
                let j: usize = 0;
                while (j < 8) : (j += 1) {
                    const at = w * 8 + j;
                    const a = padded[at];
                    const b = padded[at + 1];
                    const c = padded[at + 2];
                    if (isControl(a, _.mode) || mayStart(a, b, c)) {
                        word |= (u64(1) << @as(u6, @intCast(j * 8)));
                    }
                }
                _.words[w] = word;
                any_hit |= word;
            }

            if (any_hit != 0) {
                _.active_from = block_start;
                _.word_index = 0;
                _.current_word = _.words[0];
                return true;
            }
        }
        return false;
    }

    fn next(*_): UnseenHit? {
        while (true) {
            while (_.current_word == 0) {
                _.word_index += 1;
                if (_.word_index < 8) {
                    _.current_word = _.words[_.word_index];
                } else {
                    if (!_.loadNextBlock()) {
                        return null;
                    }
                }
            }

            const bit_pos = usize(@ctz(_.current_word));
            const at = bit_pos / 8;
            _.current_word &= (_.current_word - 1);
            const start = _.active_from + 8 * _.word_index + at;
            if (start >= _.text.len) {
                continue;
            }
            const span = wtf8CodepointAt(_.text, start);
            const place = ByteRange{ start: start, end: start + span.length };
            if (isUnseen(span.point, _.text, place)) {
                return UnseenHit{ place: place, point: span.point };
            }
        }
    }
}

fn appendUnicodeTag(out: *DefangedBytes, point: u32) {
    const hex_digits = "0123456789ABCDEF";
    out.appendSlice("‹U+");
    let buf: [8]u8 = [0; 8];
    let n: usize = 0;
    let v = point;
    while (v > 0 || n < 4) {
        buf[n] = hex_digits[usize(v & 0xF)];
        v >>= 4;
        n += 1;
    }
    while (n > 0) {
        n -= 1;
        out.appendByte(buf[n]);
    }
    out.appendSlice("›");
}

/// Makes bytes that come from a package safe to print to a terminal: what would not be seen gets a visible stand-in.
pub fn defang(text: []const u8): DefangedBytes {
    return draw(text, true);
}

/// For a name that a program reads.
pub fn defangControls(text: []const u8): DefangedBytes {
    return draw(text, false);
}

fn draw(text: []const u8, draws_invisible: bool): DefangedBytes {
    let any_special: bool = false;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const b = text[i];
        if (isControl(b, ControlMode.Draw) || b >= 0xc2) {
            any_special = true;
            break;
        }
    }
    if (!any_special) {
        return DefangedBytes.borrowed(text);
    }

    let out = DefangedBytes.ownedEmpty();
    let at: usize = 0;
    let scanner = UnseenScanner.create(text, ControlMode.Draw);
    while (hit := scanner.next()) {
        if (!draws_invisible && isIn(INVISIBLE[0..], hit.point)) {
            continue;
        }
        out.appendSlice(text[at..hit.place.start]);
        if (hit.point == 0x1b) {
            out.appendSlice("␛");
        } else if (hit.point <= 0x7f) {
            out.appendByte('^');
            out.appendByte(u8(hit.point) ^ 0x40);
        } else {
            appendUnicodeTag(*out, hit.point);
        }
        at = hit.place.end;
    }

    if (at == 0) {
        return DefangedBytes.borrowed(text);
    }
    out.appendSlice(text[at..]);
    return out;
}

/// How many more invisible characters `new_text` has.
pub fn gainedInvisible(old_opt: ([]const u8)?, new_text: []const u8): usize {
    if (old := old_opt) {
        // More than the three characters that decide if one is seen.
        const MARGIN: usize = 16;
        const head = commonPrefixLength(old, new_text);

        const old_rem = old[head..];
        const new_rem = new_text[head..];
        const old_chunks = old_rem.len / 256;
        const new_chunks = new_rem.len / 256;
        const min_chunks = if (old_chunks < new_chunks) old_chunks else new_chunks;

        let matching_chunks: usize = 0;
        while (matching_chunks < min_chunks) {
            const old_off = old_rem.len - (matching_chunks + 1) * 256;
            const new_off = new_rem.len - (matching_chunks + 1) * 256;
            let eq: bool = true;
            let k: usize = 0;
            while (k < 256) : (k += 1) {
                if (old_rem[old_off + k] != new_rem[new_off + k]) {
                    eq = false;
                    break;
                }
            }
            if (!eq) break;
            matching_chunks += 1;
        }

        const tail = 256 * matching_chunks;
        const slice_start: usize = if (head > MARGIN) head - MARGIN else 0;
        const tail_trim: usize = if (tail > MARGIN) tail - MARGIN else 0;
        const old_slice = old[slice_start..(old.len - tail_trim)];
        const new_slice = new_text[slice_start..(new_text.len - tail_trim)];

        const new_count = countInvisible(new_slice);
        if (new_count == 0) {
            return 0;
        }
        const old_count = countInvisible(old_slice);
        return if (new_count > old_count) new_count - old_count else 0;
    }
    return countInvisible(withoutUtf8Bom(new_text));
}

fn countInvisible(text: []const u8): usize {
    let count: usize = 0;
    let scanner = UnseenScanner.create(text, ControlMode.Count);
    while (hit := scanner.next()) {
        * = hit;
        count += 1;
    }
    return count;
}
