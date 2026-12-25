// Source: bun-v1.5.0 src/sema/bind/runtime/bits.rs | Eco: standalone
//! Growable bitset word helpers for runtime binding analysis.

/// RAII growable `u64` word vector backing dense bitsets.
pub struct BitWords {
    ptr: [*]u64! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): BitWords {
        return BitWords{};
    }

    fn len(): usize {
        return _.len_val;
    }

    fn isEmpty(): bool {
        return _.len_val == 0;
    }

    fn slice(): []const u64 {
        if (_.len_val == 0) {
            let empty: [0]u64 = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn sliceMut(*_): []u64 {
        if (_.len_val == 0) {
            let empty: [0]u64 = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn resize(*_, new_len: usize, fill: u64) {
        if (new_len <= _.len_val) {
            _.len_val = new_len;
            return;
        }
        if (new_len > _.cap_val) {
            let new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            while (new_cap < new_len) {
                new_cap *= 2;
            }
            unsafe {
                const mem = if (_.cap_val == 0)
                    std.heap.c_allocator.alloc(u64, new_cap) catch @panic("OOM")
                else
                    std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        let i = _.len_val;
        while (i < new_len) : (i += 1) {
            unsafe {
                _.ptr[i] = fill;
            }
        }
        _.len_val = new_len;
    }

    fn clear(*_) {
        _.len_val = 0;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe {
                std.heap.c_allocator.free(_.ptr[0.._.cap_val]);
            }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// Returns true if bit `index` is set in `words`.
@inline pub fn hasBit(words: []const u64, index: usize): bool {
    const word_idx = index / 64;
    if (word_idx >= words.len) return false;
    const shift: u6 = @intCast(index % 64);
    return ((words[word_idx] >> shift) & 1) != 0;
}

/// Sets bit `index` in `words`, growing with zeros if needed. Returns true if the bit was newly set.
@inline pub fn insertBit(words: *BitWords, index: usize): bool {
    const word_idx = index / 64;
    if (words.len() <= word_idx) {
        words.resize(word_idx + 1, 0);
    }
    const shift: u6 = @intCast(index % 64);
    const mask: u64 = @as(u64, 1) << shift;
    let slice = words.sliceMut();
    const is_new = (slice[word_idx] & mask) == 0;
    slice[word_idx] |= mask;
    return is_new;
}

/// Self-check suite mirroring the Rust unit tests in `bits.rs`.
pub fn runSelfTests() {
    // insert_crosses_word_boundary
    {
        let words = BitWords.init();
        std.debug.assert(insertBit(&words, 63));
        std.debug.assert(insertBit(&words, 64));
        std.debug.assert(words.len() == 2);
        std.debug.assert(hasBit(words.slice(), 63) && hasBit(words.slice(), 64));
        std.debug.assert(!hasBit(words.slice(), 62) && !hasBit(words.slice(), 65));
    }
    // insert_reports_repeated_index
    {
        let words = BitWords.init();
        std.debug.assert(insertBit(&words, 7));
        std.debug.assert(!insertBit(&words, 7));
    }
    // index_past_end_is_absent
    {
        let words = BitWords.init();
        std.debug.assert(!hasBit(words.slice(), 0));
        * = insertBit(&words, 3);
        std.debug.assert(!hasBit(words.slice(), 64));
        const max_u32_idx: usize = @intCast(std.math.maxInt(u32));
        std.debug.assert(!hasBit(words.slice(), max_u32_idx));
    }
}
