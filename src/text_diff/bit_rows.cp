// Source: bun-v1.5.0 src/text_diff/bit_rows.rs | Eco: standalone
import std from "std";
import * as vec_mod from "./vec.cp";
import * as core_mod from "./core.cp";

const DiffVec = vec_mod.DiffVec;
const Hunk = core_mod.Hunk;

const NOT_FREQUENT: u16 = std.math.maxInt(u16);
/// Cost of a single rare-token match in words of a row.
const MATCH_COST: usize = 4;
const MIN_LOG: usize = 1 << 16;
const GUESS_FROM: usize = 96;
const MARGIN: usize = 4;

fn divCeil(a: usize, b: usize): usize {
    if (a == 0) return 0;
    return (a - 1) / b + 1;
}

fn absDiffU32(a: u32, b: u32): usize {
    return @as(usize, if (a >= b) a - b else b - a);
}

fn absDiffUsize(a: usize, b: usize): usize {
    return if (a >= b) a - b else b - a;
}

struct CarryWord {
    word: u64,
    carry: bool,
}

inline fn nextWord(bits: u64, mask: u64, carry_in: bool): CarryWord {
    const either = bits | mask;
    const lhs = either ^ bits;
    const rhs = ~bits;
    const add1 = @addWithOverflow(lhs, rhs);
    const c_val: u64 = if (carry_in) 1 else 0;
    const add2 = @addWithOverflow(add1[0], c_val);
    const sum = add2[0];
    const carry_out = (add1[1] != 0) || (add2[1] != 0);
    return CarryWord{ word: (~sum) & either, carry: carry_out };
}

/// Keeps all rows for short `b` (`b.len <= 64 * WORDS`).
pub fn diffShort(comptime WORDS: usize, a: []const u32, b: []const u32, distinct: usize): DiffVec<Hunk> {
    const row_count = distinct + 1 + a.len;
    const zero_row: [WORDS]u64 = @splat(@as(u64, 0));
    let table = DiffVec<[WORDS]u64>.withFilled(row_count, zero_row);
    let tbl = table.sliceMut();

    // Build bitmasks for each token in b in tbl[0..distinct]
    let at: usize = 0;
    while (at < b.len) : (at += 1) {
        const tok = @as(usize, b[at]);
        const word_idx = (at / 64) % WORDS;
        const bit: u6 = @intCast(at % 64);
        tbl[tok][word_idx] |= (@as(u64, 1) << bit);
    }

    // Forward bit-parallel LCS rows in tbl[distinct..distinct + 1 + a.len]
    let cur = tbl[distinct];
    let ai: usize = 0;
    while (ai < a.len) : (ai += 1) {
        const mask = tbl[@as(usize, a[ai])];
        let carry = false;
        let w: usize = 0;
        while (w < WORDS) : (w += 1) {
            const cw = nextWord(cur[w], mask[w], carry);
            cur[w] = cw.word;
            carry = cw.carry;
        }
        tbl[distinct + 1 + ai] = cur;
    }

    // Backtrack from (a.len, b.len) to (0, 0)
    let hunks = DiffVec<Hunk>.withCapacity(16);
    let x = a.len;
    let y = b.len;
    while (true) {
        const a_hi = x;
        const b_hi = y;
        while (y > 0) {
            const pos = y - 1;
            const bit: u6 = @intCast(pos % 64);
            if (((tbl[distinct + x][(pos / 64) % WORDS] >> bit) & 1) == 1) break;
            y -= 1;
        }
        while (x > 0) {
            if (y == 0) {
                x -= 1;
                continue;
            }
            const pos = y - 1;
            const bit: u6 = @intCast(pos % 64);
            if (((tbl[distinct + x - 1][(pos / 64) % WORDS] >> bit) & 1) != 1) break;
            x -= 1;
        }
        if (x != a_hi || y != b_hi) {
            hunks.push(Hunk{ a_lo: x, a_hi: a_hi, b_lo: y, b_hi: b_hi });
        }
        if (y == 0) {
            hunks.reverse();
            return move hunks;
        }
        x -= 1;
        y -= 1;
    }
}

/// Bit-vector row with flattened multi-level summaries for O(1) amortized next-set-bit lookup.
struct Row {
    bits: DiffVec<u64>,
    start_word: usize,
    summary_bits: DiffVec<u64>,
    summary_starts: DiffVec<usize>,
    summary_lens: DiffVec<usize>,
    are_summaries_stale: bool,

    static fn buildWithBits(move bits_in: DiffVec<u64>, start_word: usize): Row {
        let summary_starts = DiffVec<usize>.withCapacity(8);
        let summary_lens = DiffVec<usize>.withCapacity(8);
        let total_summary_words: usize = 0;
        let w = bits_in.len_val;
        while (w > 1) {
            const next_w = divCeil(w, 64);
            summary_starts.push(total_summary_words);
            summary_lens.push(next_w);
            total_summary_words += next_w;
            w = next_w;
        }
        let summary_bits = DiffVec<u64>.withFilled(total_summary_words, std.math.maxInt(u64));
        return Row{
            bits: move bits_in,
            start_word: start_word,
            summary_bits: move summary_bits,
            summary_starts: move summary_starts,
            summary_lens: move summary_lens,
            are_summaries_stale: false,
        };
    }

    static fn empty(words: usize): Row {
        let init_bits = DiffVec<u64>.withFilled(words, 0);
        let empty_row = Row.buildWithBits(move init_bits, 0);
        empty_row.bits.clear();
        return move empty_row;
    }

    fn goesUp(at: usize): bool {
        const bit: u6 = @intCast(at % 64);
        return ((_.bits.get(at / 64) >> bit) & 1) == 1;
    }

    fn flip(*_, at: usize) {
        const wi = at / 64;
        const bit: u6 = @intCast(at % 64);
        _.bits.set(wi, _.bits.get(wi) ^ (@as(u64, 1) << bit));
    }

    fn setBit(*_, at_in: usize) {
        let at = at_in;
        const wi0 = at / 64;
        const bit0: u6 = @intCast(at % 64);
        const before0 = _.bits.get(wi0);
        _.bits.set(wi0, before0 | (@as(u64, 1) << bit0));
        if (before0 != 0) return;
        at /= 64;

        const levels = _.summary_starts.len();
        let lvl: usize = 0;
        while (lvl < levels) : (lvl += 1) {
            const base = _.summary_starts.get(lvl);
            const wi = at / 64;
            const bit: u6 = @intCast(at % 64);
            const before = _.summary_bits.get(base + wi);
            _.summary_bits.set(base + wi, before | (@as(u64, 1) << bit));
            if (before != 0) return;
            at /= 64;
        }
    }

    fn nextOneLevel(*_, level: usize, start_bit: usize): usize? {
        const num_levels = _.summary_starts.len();
        const is_bits = (level == 0);
        const base = if (is_bits) @as(usize, 0) else _.summary_starts.get(level - 1);
        const len = if (is_bits) _.bits.len() else _.summary_lens.get(level - 1);

        let word = start_bit / 64;
        if (word >= len) return null;
        const shift_first: u6 = @intCast(start_bit % 64);
        const raw_first = if (is_bits) _.bits.get(word) else _.summary_bits.get(base + word);
        const all_ones: u64 = std.math.maxInt(u64);
        let ones = raw_first & (all_ones << shift_first);

        while (ones == 0) {
            if (level >= num_levels) return null;
            if (next_w := _.nextOneLevel(level + 1, word + 1)) {
                word = next_w;
            } else {
                return null;
            }
            if (word >= len) return null;
            ones = if (is_bits) _.bits.get(word) else _.summary_bits.get(base + word);
            if (ones == 0) {
                const sum_base = _.summary_starts.get(level);
                const sum_wi = word / 64;
                const shift: u6 = @intCast(word % 64);
                const unknown = _.summary_bits.get(sum_base + sum_wi);
                const max_run = @as(usize, @ctz(~(unknown >> shift)));
                let zeros: usize = 0;
                while (zeros < max_run && word + zeros < len) : (zeros += 1) {
                    const val = if (is_bits) _.bits.get(word + zeros) else _.summary_bits.get(base + word + zeros);
                    if (val != 0) break;
                }
                if (zeros > 0) {
                    const clear_mask: u64 = if (zeros >= 64) std.math.maxInt(u64) else ((@as(u64, 1) << @as(u6, @intCast(zeros))) - 1) << shift;
                    _.summary_bits.set(sum_base + sum_wi, unknown & (~clear_mask));
                    word += zeros - 1;
                }
            }
        }
        return word * 64 + @as(usize, @ctz(ones));
    }

    fn advanceMask(*_, mask: []const u64): bool {
        _.are_summaries_stale = true;
        const n = _.bits.len_val;
        let b = _.bits.sliceMut();
        let carry = false;
        let w = _.start_word;
        while (w < n) : (w += 1) {
            const cw = nextWord(b[w], mask[w], carry);
            b[w] = cw.word;
            carry = cw.carry;
        }
        return carry;
    }
}

struct PartRange {
    lo: usize,
    hi: usize,
}

/// Inverted index of token positions in `b` for hybrid bit-parallel + Hunt-Szymanski LCS.
pub struct Matches {
    words: usize,
    starts: DiffVec<u32>,
    places: DiffVec<u32>,
    frequent: DiffVec<u16>,
    masks: DiffVec<u64>,

    static fn build(b: []const u32, distinct: usize): Matches {
        const words = divCeil(b.len, 64);
        let starts = DiffVec<u32>.withFilled(distinct + 1, 0);
        let i: usize = 0;
        while (i < b.len) : (i += 1) {
            const tok = @as(usize, b[i]);
            starts.set(tok, starts.get(tok) + 1);
        }
        let frequent = DiffVec<u16>.withFilled(distinct, NOT_FREQUENT);
        let rows: u16 = 0;
        let end: u32 = 0;
        i = 0;
        while (i < distinct) : (i += 1) {
            const cnt = starts.get(i);
            if (@as(usize, cnt) * MATCH_COST > words) {
                frequent.set(i, rows);
                rows += 1;
            }
            end += cnt;
            starts.set(i, end);
        }
        starts.set(distinct, end);

        let places = DiffVec<u32>.withFilled(b.len, 0);
        let rev = b.len;
        while (rev > 0) {
            rev -= 1;
            const tok = @as(usize, b[rev]);
            const st = starts.get(tok) - 1;
            starts.set(tok, st);
            places.set(@as(usize, st), @intCast(rev));
        }

        let masks = DiffVec<u64>.init();
        return Matches{
            words: words,
            starts: move starts,
            places: move places,
            frequent: move frequent,
            masks: move masks,
        };
    }

    fn placesSlice(token: u32): []const u32 {
        const t = @as(usize, token);
        const lo = @as(usize, _.starts.get(t));
        const hi = @as(usize, _.starts.get(t + 1));
        return _.places.slice()[lo..hi];
    }

    fn rowCost(token: u32): usize {
        const t = @as(usize, token);
        if (_.frequent.get(t) == NOT_FREQUENT) {
            return _.placesSlice(token).len * MATCH_COST;
        }
        return _.words;
    }

    /// Estimated work in 64-bit words.
    fn cost(a: []const u32): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < a.len) : (i += 1) {
            total += _.rowCost(a[i]);
        }
        return total;
    }

    /// Lower bound on edit distance from token frequency differences.
    fn leastEdits(a: []const u32): usize {
        const distinct = _.frequent.len_val;
        let counts = DiffVec<u32>.withFilled(distinct, 0);
        let i: usize = 0;
        while (i < a.len) : (i += 1) {
            const tok = @as(usize, a[i]);
            counts.set(tok, counts.get(tok) + 1);
        }
        let total: usize = 0;
        i = 0;
        while (i < distinct) : (i += 1) {
            const in_a = counts.get(i);
            const in_b = _.starts.get(i + 1) - _.starts.get(i);
            total += absDiffU32(in_a, in_b);
        }
        return total;
    }

    fn advance(row: *Row, token: u32, do_log: bool, log: *DiffVec<u64>): bool {
        const freq = _.frequent.get(@as(usize, token));
        if (freq != NOT_FREQUENT) {
            if (do_log) {
                log.appendSlice(row.bits.slice()[row.start_word..]);
            }
            const mask_start = @as(usize, freq) * _.words;
            return row.advanceMask(_.masks.slice()[mask_start..mask_start + _.words]);
        }
        if (row.are_summaries_stale) {
            row.are_summaries_stale = false;
            @memset(row.summary_bits.sliceMut(), std.math.maxInt(u64));
        }
        let min_pos = row.start_word * 64;
        const max_pos = row.bits.len_val * 64;
        const pl = _.placesSlice(token);
        let pi: usize = 0;
        while (pi < pl.len) : (pi += 1) {
            const at = @as(usize, pl[pi]);
            if (at >= max_pos) break;
            if (at < min_pos || row.goesUp(at)) continue;
            const one_opt = row.nextOneLevel(0, at);
            row.setBit(at);
            if (do_log) {
                log.push(@intCast(at));
                if (one := one_opt) {
                    log.push(@intCast(one));
                }
            }
            if (one := one_opt) {
                row.flip(one);
                min_pos = one + 1;
            } else {
                return true;
            }
        }
        return false;
    }

    fn advanceWithin(row: *Row, target_words: usize, tokens: []const u32, dummy_log: *DiffVec<u64>): usize {
        const clamped = @max(row.bits.len_val, @min(target_words, _.words));
        row.bits.resize(clamped, 0);
        let gained: usize = 0;
        let i: usize = 0;
        while (i < tokens.len) : (i += 1) {
            if (_.advance(row, tokens[i], false, dummy_log)) {
                gained += 1;
            }
        }
        return gained;
    }

    fn guess(a: []const u32, total_cost: usize): usize {
        const tokens = a.len + _.places.len_val;
        let freq_count: usize = 0;
        let i: usize = 0;
        while (i < a.len) : (i += 1) {
            if (_.frequent.get(@as(usize, a[i])) != NOT_FREQUENT) {
                freq_count += 1;
            }
        }
        const frequent_cost = freq_count * _.words;
        if (frequent_cost < @max(GUESS_FROM * a.len, (total_cost / 4) * 3)) {
            return tokens;
        }
        let grow_row = Row.empty(_.words);
        let dummy_log = DiffVec<u64>.init();
        let ones: usize = 0;
        let place: usize = 0;
        let ahead: usize = 0;
        let x: usize = 0;
        while (x < a.len) {
            const chunk_end = @min(x + 64, a.len);
            if (4 * x >= a.len && 2 * ones * a.len < x * @min(a.len, _.places.len_val)) {
                return tokens;
            }
            const expected = ((ones + 64) * (a.len - x) / (x + 64)) * 40;
            const rest = 64 * (_.words - grow_row.start_word);
            let best_missing: isize = 0;
            let best_at: usize = grow_row.start_word;
            let missing: isize = 0;
            let wi = grow_row.start_word;
            while (wi < grow_row.bits.len_val) : (wi += 1) {
                const wpop = @as(usize, @popCount(grow_row.bits.get(wi)));
                missing += @as(isize, @intCast(expected)) - @as(isize, @intCast(rest * wpop));
                if (missing < best_missing || (missing == best_missing && wi + 1 < best_at)) {
                    best_missing = missing;
                    best_at = wi + 1;
                }
            }
            ahead = if (best_at > place) ahead / 2 else ahead + 16;
            place = best_at;
            grow_row.start_word = @max(grow_row.start_word, place -| MARGIN);
            const target_words = place + MARGIN + @min(ahead, _.words / 8);
            ones += _.advanceWithin(*grow_row, target_words, a[x..chunk_end], *dummy_log);
            x = chunk_end;
        }
        return tokens - 2 * ones;
    }

    fn goBack(row: *Row, token: u32, logged: []const u64) {
        if (_.frequent.get(@as(usize, token)) == NOT_FREQUENT) {
            let i: usize = 0;
            while (i < logged.len) : (i += 1) {
                row.flip(@as(usize, @intCast(logged[i])));
            }
        } else {
            @memcpy(row.bits.sliceMut()[row.start_word..], logged);
        }
    }

    fn fillMasks(*_) {
        _.masks.clear();
        const distinct = _.frequent.len();
        let tok: usize = 0;
        while (tok < distinct) : (tok += 1) {
            if (_.frequent.get(tok) != NOT_FREQUENT) {
                const start = _.masks.len();
                _.masks.resize(start + _.words, 0);
                const pl = _.placesSlice(@intCast(tok));
                let pi: usize = 0;
                while (pi < pl.len) : (pi += 1) {
                    const at = @as(usize, pl[pi]);
                    const wi = start + at / 64;
                    const bit: u6 = @intCast(at % 64);
                    _.masks.set(wi, _.masks.get(wi) | (@as(u64, 1) << bit));
                }
            }
        }
    }

    /// Marks changed elements in `changed_a` and `changed_b` using checkpointed bit-parallel LCS.
    fn mark(
        *_,
        a: []const u32,
        total_cost: usize,
        max_edits_in: usize,
        changed_a: []bool,
        changed_b: []bool,
    ) {
        _.fillMasks();

        const max_log = @max(MIN_LOG, @as(usize, std.math.sqrt(total_cost *| _.words)));
        let parts = DiffVec<PartRange>.withCapacity(16);
        let start: usize = 0;
        let logged: usize = 0;
        let x: usize = 0;
        while (x < a.len) : (x += 1) {
            logged += _.rowCost(a[x]);
            if (logged >= max_log || x + 1 == a.len) {
                parts.push(PartRange{ lo: start, hi: x + 1 });
                start = x + 1;
                logged = 0;
            }
        }

        let mark_row = Row.empty(_.words);
        let dummy_log = DiffVec<u64>.init();
        let saved_bits = DiffVec<u64>.init();
        let saved_starts = DiffVec<usize>.withCapacity(parts.len() + 1);
        let saved_lens = DiffVec<usize>.withCapacity(parts.len() + 1);
        saved_starts.push(0);
        saved_lens.push(0);

        const guess_val = if (parts.len() > 2) _.guess(a, total_cost) else a.len + changed_b.len;
        const max_edits = @min(max_edits_in, guess_val);
        const max_deleted = (max_edits + a.len - changed_b.len) / 2;
        const max_inserted = max_edits - max_deleted;
        let ones: usize = 0;
        let ones_before: usize = 0;

        const num_forward = parts.len() -| 1;
        let pi: usize = 0;
        while (pi < num_forward) : (pi += 1) {
            const part = parts.get(pi);
            let px = part.lo;
            while (px < part.hi) {
                const chunk_end = @min(px + 64, part.hi);
                if (ones + max_deleted < px) {
                    @memset(changed_a, true);
                    @memset(changed_b, true);
                    return;
                }
                while (mark_row.start_word < mark_row.bits.len_val) {
                    const wpop = @as(usize, @popCount(mark_row.bits.get(mark_row.start_word)));
                    if (ones_before + wpop + max_deleted >= px) break;
                    ones_before += wpop;
                    mark_row.start_word += 1;
                }
                const target_words = divCeil(ones + (chunk_end - px) + max_inserted, 64);
                ones += _.advanceWithin(*mark_row, target_words, a[px..chunk_end], *dummy_log);
                px = chunk_end;
            }
            saved_starts.push(saved_bits.len());
            saved_lens.push(mark_row.bits.len_val);
            saved_bits.appendSlice(mark_row.bits.slice());
        }

        let y = changed_b.len;
        let log = DiffVec<u64>.init();
        let log_starts = DiffVec<usize>.init();

        let rev_pi = parts.len();
        while (rev_pi > 0) {
            rev_pi -= 1;
            const part = parts.get(rev_pi);
            const sb_start = saved_starts.get(rev_pi);
            const sb_len = saved_lens.get(rev_pi);
            const need_words = divCeil(y, 64);
            let bits = DiffVec<u64>.withCapacity(@max(sb_len, need_words));
            if (sb_len > 0) {
                bits.appendSlice(saved_bits.slice()[sb_start..sb_start + sb_len]);
            }
            bits.resize(need_words, 0);

            let start_word = y / 64;
            if (start_word > bits.len()) start_word = bits.len();
            let part_ones: usize = 0;
            const part_len = part.hi - part.lo;
            while (start_word > 0 && part_ones <= part_len) {
                start_word -= 1;
                part_ones += @as(usize, @popCount(bits.get(start_word)));
            }

            let part_row = Row.buildWithBits(move bits, start_word);
            log_starts.clear();
            let k = part.lo;
            while (k < part.hi) : (k += 1) {
                log_starts.push(log.len());
                * = _.advance(*part_row, a[k], true, *log);
            }

            let bx = part.hi;
            let li = log_starts.len();
            while (bx > part.lo) {
                bx -= 1;
                li -= 1;
                const log_start = log_starts.get(li);
                while (y > 0 && !part_row.goesUp(y - 1)) {
                    y -= 1;
                    changed_b[y] = true;
                }
                if (y == 0) {
                    @memset(changed_a[0..bx + 1], true);
                    return;
                }
                _.goBack(*part_row, a[bx], log.slice()[log_start..]);
                log.truncate(log_start);
                if (part_row.goesUp(y - 1)) {
                    changed_a[bx] = true;
                } else {
                    y -= 1;
                }
            }
        }
        if (y > 0) {
            @memset(changed_b[0..y], true);
        }
    }
}
