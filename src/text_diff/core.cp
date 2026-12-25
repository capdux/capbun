import std from "std";
import * as vec_mod from "./vec.cp";

const DiffVec = vec_mod.DiffVec;
const CodeUnits = vec_mod.CodeUnits;

/// `a[a_lo..a_hi]` was replaced by `b[b_lo..b_hi]`. Either range may be empty
/// (pure insertion / pure deletion) but not both.
pub struct Hunk {
    a_lo: usize,
    a_hi: usize,
    b_lo: usize,
    b_hi: usize,

    fn deleted(): usize {
        return _.a_hi - _.a_lo;
    }

    fn inserted(): usize {
        return _.b_hi - _.b_lo;
    }

    fn isSingleEdit(): bool {
        return _.deleted() == 0 || _.inserted() == 0;
    }

    fn touches(next: Hunk): bool {
        return _.a_hi == next.a_lo && _.b_hi == next.b_lo;
    }
}

/// One replacement, as code units of the texts and as indices of their tokens.
pub struct Edit {
    units: Hunk,
    tokens: Hunk,
}

pub const EMPTY: u32 = std.math.maxInt(u32);
pub const MAX_LEN: usize = @as(usize, std.math.maxInt(i32)) / 4;

const PROBES: usize = 64;
const NONE: i32 = @divTrunc(std.math.minInt(i32), 2);
const MIN_PROBE: usize = 64;
const ANCHOR_COVERAGE: usize = 4;

const LINE_PROBE: usize = 64;
const LINE_EXHAUSTIVE_MAX: usize = 1024;
const LINE_EXHAUSTIVE_PER_ELEM: usize = 16;
const LINE_EXHAUSTIVE_QUOTA: usize = 8_000_000;
const LINE_WORK_BASE: usize = 12_000_000;
const LINE_WORK_PER_TOKEN: usize = 64;

pub struct InternSlot {
    tag: u32 = 0,
    id: u32 = EMPTY,
}

pub struct OverflowEntry {
    hash: u64,
    key: CodeUnits,
    id: u32,
}

/// Hash a CodeUnits slice in UTF-16 form so Latin-1 and UTF-16 with equal code units produce the same hash.
pub fn hashCodeUnits(s: CodeUnits): u64 {
    switch (s) {
        .utf16 u => {
            return std.hash.Wyhash.hash(0, std.mem.sliceAsBytes(u));
        },
        .latin1 b => {
            let wide: [64]u16 = undefined;
            if (b.len <= 64) {
                let i: usize = 0;
                while (i < b.len) : (i += 1) {
                    wide[i] = @as(u16, b[i]);
                }
                return std.hash.Wyhash.hash(0, std.mem.sliceAsBytes(wide[0..b.len]));
            }
            let hasher = std.hash.Wyhash.init(0);
            let pos: usize = 0;
            while (pos < b.len) {
                const chunk_len = @min(@as(usize, 64), b.len - pos);
                let i: usize = 0;
                while (i < chunk_len) : (i += 1) {
                    wide[i] = @as(u16, b[pos + i]);
                }
                hasher.update(std.mem.sliceAsBytes(wide[0..chunk_len]));
                pos += chunk_len;
            }
            return hasher.final();
        },
    }
}

fn nextPow2(n: usize): usize {
    if (n <= 16) return 16;
    return std.math.ceilPowerOfTwo(usize, n) catch n;
}

/// Open-addressing interner from `CodeUnits` to dense `u32` token id.
pub struct Interner {
    slots: DiffVec<InternSlot>,
    mask: usize,
    lines: DiffVec<CodeUnits>,
    overflow: DiffVec<OverflowEntry>,

    static fn init(): Interner {
        return Interner.withCapacity(16);
    }

    static fn withCapacity(expected: usize): Interner {
        const doubled = expected *| 2;
        const cap = nextPow2(if (doubled < 16) 16 else doubled);
        let slots = DiffVec<InternSlot>.withFilled(cap, InternSlot{ tag: 0, id: EMPTY });
        let lines = DiffVec<CodeUnits>.withCapacity(expected);
        let overflow = DiffVec<OverflowEntry>.init();
        return Interner{
            slots: move slots,
            mask: cap - 1,
            lines: move lines,
            overflow: move overflow,
        };
    }

    fn count(): usize {
        return _.lines.len_val;
    }

    fn pushNew(*_, s: CodeUnits): u32 {
        const id: u32 = @intCast(_.lines.len());
        _.lines.push(s);
        return id;
    }

    fn intern(*_, s: CodeUnits): u32 {
        const h = hashCodeUnits(s);
        const tag: u32 = @truncate(h >> 32);
        let idx: usize = @as(usize, @truncate(h)) & _.mask;
        let probe: usize = 0;
        while (probe < PROBES) : (probe += 1) {
            const slot = _.slots.get(idx);
            if (slot.id == EMPTY) {
                const id: u32 = @intCast(_.lines.len());
                _.slots.set(idx, InternSlot{ tag: tag, id: id });
                _.lines.push(s);
                if (_.lines.len() * 2 > _.slots.len()) {
                    _.grow();
                }
                return id;
            }
            if (slot.tag == tag && vec_mod.isSameUnits(_.lines.get(@as(usize, slot.id)), s)) {
                return slot.id;
            }
            idx = (idx + 1) & _.mask;
        }
        return _.internOverflow(h, s);
    }

    fn internOverflow(*_, h: u64, s: CodeUnits): u32 {
        const n = _.overflow.len_val;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const entry = _.overflow.get(i);
            if (entry.hash == h && vec_mod.isSameUnits(entry.key, s)) {
                return entry.id;
            }
        }
        const id: u32 = @intCast(_.lines.len());
        _.lines.push(s);
        _.overflow.push(OverflowEntry{ hash: h, key: s, id: id });
        return id;
    }

    fn grow(*_) {
        const new_cap = nextPow2(_.lines.len() * 4);
        let new_slots = DiffVec<InternSlot>.withFilled(new_cap, InternSlot{ tag: 0, id: EMPTY });
        let new_overflow = DiffVec<OverflowEntry>.init();
        const new_mask = new_cap - 1;
        const total = _.lines.len();
        let id: usize = 0;
        while (id < total) : (id += 1) {
            const s = _.lines.get(id);
            const h = hashCodeUnits(s);
            const tag: u32 = @truncate(h >> 32);
            let idx: usize = @as(usize, @truncate(h)) & new_mask;
            let placed = false;
            let probe: usize = 0;
            while (probe < PROBES) : (probe += 1) {
                if (new_slots.get(idx).id == EMPTY) {
                    new_slots.set(idx, InternSlot{ tag: tag, id: @intCast(id) });
                    placed = true;
                    break;
                }
                idx = (idx + 1) & new_mask;
            }
            if (!placed) {
                new_overflow.push(OverflowEntry{ hash: h, key: s, id: @intCast(id) });
            }
        }
        _.slots = move new_slots;
        _.overflow = move new_overflow;
        _.mask = new_mask;
    }

    fn find(s: CodeUnits): u32? {
        const h = hashCodeUnits(s);
        const tag: u32 = @truncate(h >> 32);
        let idx: usize = @as(usize, @truncate(h)) & _.mask;
        let probe: usize = 0;
        while (probe < PROBES) : (probe += 1) {
            const slot = _.slots.get(idx);
            if (slot.id == EMPTY) {
                return null;
            }
            if (slot.tag == tag && vec_mod.isSameUnits(_.lines.get(@as(usize, slot.id)), s)) {
                return slot.id;
            }
            idx = (idx + 1) & _.mask;
        }
        const n = _.overflow.len_val;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const entry = _.overflow.get(i);
            if (entry.hash == h && vec_mod.isSameUnits(entry.key, s)) {
                return entry.id;
            }
        }
        return null;
    }
}

pub fn commonPrefixU32(a: []const u32, b: []const u32): usize {
    const n = @min(a.len, b.len);
    let i: usize = 0;
    while (i < n && a[i] == b[i]) : (i += 1) {}
    return i;
}

pub fn commonSuffixU32(a: []const u32, b: []const u32): usize {
    const na = a.len;
    const nb = b.len;
    const n = @min(na, nb);
    let i: usize = 0;
    while (i < n && a[na - 1 - i] == b[nb - 1 - i]) : (i += 1) {}
    return i;
}

fn pushTrimmed(a: []const u32, b: []const u32, h_in: Hunk, out: *DiffVec<Hunk>) {
    let h = h_in;
    const p = commonPrefixU32(a[h.a_lo..h.a_hi], b[h.b_lo..h.b_hi]);
    h.a_lo += p;
    h.b_lo += p;
    const s = commonSuffixU32(a[h.a_lo..h.a_hi], b[h.b_lo..h.b_hi]);
    h.a_hi -= s;
    h.b_hi -= s;
    if (h.a_lo < h.a_hi || h.b_lo < h.b_hi) {
        out.push(h);
    }
}

/// Collects maximal runs of changed elements into hunks.
pub fn hunksFromChanged(
    a: []const u32,
    b: []const u32,
    changed_a: []const bool,
    changed_b: []const bool,
    out: *DiffVec<Hunk>,
) {
    const n = changed_a.len;
    const m = changed_b.len;
    let i: usize = 0;
    let j: usize = 0;
    while (i < n || j < m) {
        if (i < n && j < m && !changed_a[i] && !changed_b[j]) {
            i += 1;
            j += 1;
            continue;
        }
        const a_lo = i;
        const b_lo = j;
        while (i < n && changed_a[i]) : (i += 1) {}
        while (j < m && changed_b[j]) : (j += 1) {}
        pushTrimmed(a, b, Hunk{ a_lo: a_lo, a_hi: i, b_lo: b_lo, b_hi: j }, out);
    }
}

pub struct SharedMarkArgs {
    distinct: usize,
    max_edits: usize,
    unshared_a: usize,
    unshared_b: usize,
}

/// Filters out tokens that never occur on the other side, runs `search_fn` on the surviving
/// shared tokens, and merges results into hunks in original token coordinates.
pub fn diffSharedTokens(
    ta: []const u32,
    tb: []const u32,
    uniq: usize,
    max_edits: usize,
    search_fn: *const fn ([]const u32, []const u32, usize, usize, []bool, []bool),
): DiffVec<Hunk> {
    const na = ta.len;
    const nb = tb.len;
    let occurs_a = DiffVec<bool>.withFilled(uniq, false);
    let occurs_b = DiffVec<bool>.withFilled(uniq, false);
    let i: usize = 0;
    while (i < na) : (i += 1) {
        occurs_a.set(@as(usize, ta[i]), true);
    }
    i = 0;
    while (i < nb) : (i += 1) {
        occurs_b.set(@as(usize, tb[i]), true);
    }

    let changed_a = DiffVec<bool>.withFilled(na, false);
    let changed_b = DiffVec<bool>.withFilled(nb, false);
    let ra = DiffVec<u32>.withCapacity(na);
    let rb = DiffVec<u32>.withCapacity(nb);

    i = 0;
    while (i < na) : (i += 1) {
        const t = ta[i];
        if (!occurs_b.get(@as(usize, t))) {
            changed_a.set(i, true);
        } else {
            ra.push(t);
        }
    }
    i = 0;
    while (i < nb) : (i += 1) {
        const t = tb[i];
        if (!occurs_a.get(@as(usize, t))) {
            changed_b.set(i, true);
        } else {
            rb.push(t);
        }
    }

    if (ra.len() > 0 && rb.len() > 0) {
        let rchanged_a = DiffVec<bool>.withFilled(ra.len(), false);
        let rchanged_b = DiffVec<bool>.withFilled(rb.len(), false);
        const unshared = (na - ra.len()) + (nb - rb.len());
        const rem_edits = max_edits -| unshared;
        search_fn(ra.slice(), rb.slice(), uniq, rem_edits, rchanged_a.sliceMut(), rchanged_b.sliceMut());

        let at: usize = 0;
        i = 0;
        while (i < na) : (i += 1) {
            if (!changed_a.get(i)) {
                if (rchanged_a.get(at)) {
                    changed_a.set(i, true);
                }
                at += 1;
            }
        }
        at = 0;
        i = 0;
        while (i < nb) : (i += 1) {
            if (!changed_b.get(i)) {
                if (rchanged_b.get(at)) {
                    changed_b.set(i, true);
                }
                at += 1;
            }
        }
    } else {
        // One side had no shared tokens, so everything remaining on the other side is changed.
        if (ra.len() > 0) {
            i = 0;
            while (i < na) : (i += 1) {
                changed_a.set(i, true);
            }
        }
        if (rb.len() > 0) {
            i = 0;
            while (i < nb) : (i += 1) {
                changed_b.set(i, true);
            }
        }
    }

    let hunks = DiffVec<Hunk>.withCapacity(16);
    hunksFromChanged(ta, tb, changed_a.slice(), changed_b.slice(), *hunks);
    return move hunks;
}

// ───────────────────────────── Myers bounded search ─────────────────────────────

struct Point {
    x: usize,
    y: usize,
}

struct DiagRange {
    lo: i32,
    hi: i32,
}

struct SplitResult {
    is_exact: bool,
    at: Point,
    rev_at: Point,
    distance: usize,
}

struct Job {
    alo: u32,
    ahi: u32,
    blo: u32,
    bhi: u32,
    probe: u32,
    exhaustive: bool,
}

struct AnchorPair {
    i: u32,
    j: u32,
}

fn diagRange(d: i32, n: i32, m: i32): DiagRange {
    let lo = -d;
    if (lo < -m) {
        lo = -m + ((d - m) & 1);
    }
    let hi = d;
    if (hi > n) {
        hi = n - ((d - n) & 1);
    }
    return DiagRange{ lo: lo, hi: hi };
}

fn inVain(depth: usize): isize {
    return @intCast((depth + 1) * (depth + 2));
}

fn exhaustiveDepth(n: usize): usize {
    const by_elem = @as(usize, std.math.sqrt(n *| LINE_EXHAUSTIVE_PER_ELEM));
    const denom = if (n == 0) @as(usize, 1) else n;
    const by_quota = LINE_EXHAUSTIVE_QUOTA / denom;
    return @min(LINE_EXHAUSTIVE_MAX, @min(by_elem, by_quota));
}

struct MyersRunner {
    a: []const u32,
    b: []const u32,
    vf: DiffVec<i32>,
    vb: DiffVec<i32>,
    stack: DiffVec<Job>,
    work_left: isize,
    drop_left: isize,
    max_id: usize,
    count_a: DiffVec<u32>,
    count_b: DiffVec<u32>,
    pos_b: DiffVec<u32>,
    pairs: DiffVec<AnchorPair>,
    tails: DiffVec<u32>,
    prev: DiffVec<u32>,

    static fn init(a: []const u32, b: []const u32): MyersRunner {
        const work = LINE_WORK_BASE + (a.len + b.len) * LINE_WORK_PER_TOKEN;
        return MyersRunner{
            a: a,
            b: b,
            vf: DiffVec<i32>.init(),
            vb: DiffVec<i32>.init(),
            stack: DiffVec<Job>.withCapacity(64),
            work_left: @intCast(work),
            drop_left: @intCast(work),
            max_id: 0,
            count_a: DiffVec<u32>.init(),
            count_b: DiffVec<u32>.init(),
            pos_b: DiffVec<u32>.init(),
            pairs: DiffVec<AnchorPair>.init(),
            tails: DiffVec<u32>.init(),
            prev: DiffVec<u32>.init(),
        };
    }

    fn secondDepth(alo: usize, ahi: usize, blo: usize, bhi: usize, probe: usize, exhaustive: bool): usize {
        if (!exhaustive) return 0;
        const left = _.work_left - inVain(probe);
        if (left <= 0) return 0;
        const by_work = @as(usize, std.math.sqrt(@as(usize, @intCast(left)) / 2));
        return @min(exhaustiveDepth((ahi - alo) + (bhi - blo)), by_work);
    }

    fn middle(*_, alo: usize, ahi: usize, blo: usize, bhi: usize, depth: usize): SplitResult {
        const sa = _.a[alo..ahi];
        const sb = _.b[blo..bhi];
        const n: i32 = @intCast(sa.len);
        const m: i32 = @intCast(sb.len);
        const delta = n - m;
        const dmax = @divTrunc(n + m + 1, 2);
        const depth_i32: i32 = @intCast(@min(depth, @as(usize, @intCast(dmax))));
        const bmax = @min(dmax, depth_i32);
        const off = bmax + 1;
        const size: usize = @intCast(2 * bmax + 3);

        _.vf.clear();
        _.vf.resize(size, NONE);
        _.vb.clear();
        _.vb.resize(size, NONE);
        let vf = _.vf.sliceMut();
        let vb = _.vb.sliceMut();
        vf[@as(usize, @intCast(off + 1))] = 0;
        vb[@as(usize, @intCast(off + 1))] = 0;

        const front = (delta & 1) != 0;
        let d: i32 = 0;
        while (d <= bmax) : (d += 1) {
            // Forward phase
            const fr = diagRange(d, n, m);
            let k = fr.lo;
            const clo_f = delta - (d - 1);
            const chi_f = delta + (d - 1);
            let lim_f = if (n < m + k) n else m + k;
            let idx_f: usize = @intCast(k + off);
            let lo_f = vf[idx_f - 1];
            while (k <= fr.hi) {
                const hi_f = vf[idx_f + 1];
                let x = if (lo_f + 1 > hi_f) lo_f + 1 else hi_f;
                if (x > lim_f) x = lim_f;
                if (x >= 0) {
                    const y = x - k;
                    if (x < n && y < m && sa[@as(usize, @intCast(x))] == sb[@as(usize, @intCast(y))]) {
                        const xu: usize = @intCast(x);
                        const yu: usize = @intCast(y);
                        x += 1 + @as(i32, @intCast(commonPrefixU32(sa[xu + 1..], sb[yu + 1..])));
                    }
                    vf[idx_f] = x;
                    if (front && k >= clo_f && k <= chi_f) {
                        const x2 = vb[@as(usize, @intCast(delta - k + off))];
                        if (x2 >= 0 && x + x2 >= n) {
                            const pt = Point{ x: alo + @as(usize, @intCast(x)), y: blo + @as(usize, @intCast(x - k)) };
                            return SplitResult{ is_exact: true, at: pt, rev_at: pt, distance: @intCast(2 * d - 1) };
                        }
                    }
                }
                lo_f = hi_f;
                k += 2;
                idx_f += 2;
                lim_f = if (lim_f + 2 < n) lim_f + 2 else n;
            }

            // Reverse phase
            const rr = diagRange(d, n, m);
            let k2 = rr.lo;
            const clo_r = delta - d;
            const chi_r = delta + d;
            let lim_r = if (n < m + k2) n else m + k2;
            let idx_r: usize = @intCast(k2 + off);
            let lo_r = vb[idx_r - 1];
            while (k2 <= rr.hi) {
                const hi_r = vb[idx_r + 1];
                let x2 = if (lo_r + 1 > hi_r) lo_r + 1 else hi_r;
                if (x2 > lim_r) x2 = lim_r;
                if (x2 >= 0) {
                    const y2 = x2 - k2;
                    if (x2 < n && y2 < m) {
                        const xu2: usize = @intCast(x2);
                        const yu2: usize = @intCast(y2);
                        if (sa[sa.len - 1 - xu2] == sb[sb.len - 1 - yu2]) {
                            x2 += 1 + @as(i32, @intCast(commonSuffixU32(sa[0..sa.len - xu2 - 1], sb[0..sb.len - yu2 - 1])));
                        }
                    }
                    vb[idx_r] = x2;
                    if (!front && k2 >= clo_r && k2 <= chi_r) {
                        const kf = delta - k2;
                        const xf = vf[@as(usize, @intCast(kf + off))];
                        if (xf >= 0 && xf + x2 >= n) {
                            const pt = Point{ x: alo + @as(usize, @intCast(xf)), y: blo + @as(usize, @intCast(xf - kf)) };
                            return SplitResult{ is_exact: true, at: pt, rev_at: pt, distance: @intCast(2 * d) };
                        }
                    }
                }
                lo_r = hi_r;
                k2 += 2;
                idx_r += 2;
                lim_r = if (lim_r + 2 < n) lim_r + 2 else n;
            }
        }

        // Greedy best forward & reverse points
        let best_f_score: i32 = -1;
        let best_fx: i32 = 0;
        let best_fy: i32 = 0;
        let best_r_score: i32 = -1;
        let best_rx: i32 = 0;
        let best_ry: i32 = 0;
        let kk = -bmax;
        while (kk <= bmax) : (kk += 1) {
            const idx: usize = @intCast(kk + off);
            const xf = vf[idx];
            if (xf >= 0 && xf - kk <= m && 2 * xf - kk > best_f_score) {
                best_f_score = 2 * xf - kk;
                best_fx = xf;
                best_fy = xf - kk;
            }
            const xr = vb[idx];
            if (xr >= 0 && xr - kk <= m && 2 * xr - kk > best_r_score) {
                best_r_score = 2 * xr - kk;
                best_rx = xr;
                best_ry = xr - kk;
            }
        }
        return SplitResult{
            is_exact: false,
            at: Point{ x: alo + @as(usize, @intCast(best_fx)), y: blo + @as(usize, @intCast(best_fy)) },
            rev_at: Point{ x: ahi - @as(usize, @intCast(best_rx)), y: bhi - @as(usize, @intCast(best_ry)) },
            distance: 0,
        };
    }

    fn ensureAnchors(*_) {
        if (_.max_id > 0) return;
        let mx: u32 = 0;
        let i: usize = 0;
        while (i < _.a.len) : (i += 1) {
            if (_.a[i] > mx) mx = _.a[i];
        }
        i = 0;
        while (i < _.b.len) : (i += 1) {
            if (_.b[i] > mx) mx = _.b[i];
        }
        const ids = @as(usize, mx) + 1;
        _.max_id = ids;
        _.count_a.resize(ids, 0);
        _.count_b.resize(ids, 0);
        _.pos_b.resize(ids, 0);
    }

    fn splitAtAnchors(*_, alo: usize, ahi: usize, blo: usize, bhi: usize): bool {
        _.work_left -= @as(isize, @intCast((ahi - alo) + (bhi - blo)));
        _.ensureAnchors();

        let i: usize = alo;
        while (i < ahi) : (i += 1) {
            const id = @as(usize, _.a[i]);
            _.count_a.set(id, _.count_a.get(id) + 1);
        }
        let j: usize = blo;
        while (j < bhi) : (j += 1) {
            const id = @as(usize, _.b[j]);
            _.count_b.set(id, _.count_b.get(id) + 1);
            _.pos_b.set(id, @intCast(j));
        }

        _.pairs.clear();
        i = alo;
        while (i < ahi) : (i += 1) {
            const id = @as(usize, _.a[i]);
            if (_.count_a.get(id) == 1 && _.count_b.get(id) == 1) {
                _.pairs.push(AnchorPair{ i: @intCast(i), j: _.pos_b.get(id) });
            }
        }

        i = alo;
        while (i < ahi) : (i += 1) {
            _.count_a.set(@as(usize, _.a[i]), 0);
        }
        j = blo;
        while (j < bhi) : (j += 1) {
            _.count_b.set(@as(usize, _.b[j]), 0);
        }

        const shorter = @min(ahi - alo, bhi - blo);
        const needed = @max(@as(usize, 1), shorter / ANCHOR_COVERAGE);
        if (_.pairs.len() < needed) return false;

        _.tails.clear();
        _.prev.clear();
        _.prev.resize(_.pairs.len(), EMPTY);

        let idx: usize = 0;
        while (idx < _.pairs.len()) : (idx += 1) {
            const pj = _.pairs.get(idx).j;
            let lo: usize = 0;
            let hi: usize = _.tails.len();
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                if (_.pairs.get(@as(usize, _.tails.get(mid))).j < pj) {
                    lo = mid + 1;
                } else {
                    hi = mid;
                }
            }
            if (lo > 0) {
                _.prev.set(idx, _.tails.get(lo - 1));
            }
            if (lo == _.tails.len()) {
                _.tails.push(@intCast(idx));
            } else {
                _.tails.set(lo, @intCast(idx));
            }
        }

        if (_.tails.len() < needed) return false;

        let cur = _.tails.get(_.tails.len() - 1);
        _.tails.clear();
        while (cur != EMPTY) {
            _.tails.push(cur);
            cur = _.prev.get(@as(usize, cur));
        }

        let ea = ahi;
        let eb = bhi;
        let ti: usize = 0;
        while (ti < _.tails.len()) : (ti += 1) {
            const pair = _.pairs.get(@as(usize, _.tails.get(ti)));
            const pi = @as(usize, pair.i);
            const pj = @as(usize, pair.j);
            if (pi + 1 < ea || pj + 1 < eb) {
                _.stack.push(Job{
                    alo: @intCast(pi + 1),
                    ahi: @intCast(ea),
                    blo: @intCast(pj + 1),
                    bhi: @intCast(eb),
                    probe: @intCast(LINE_PROBE),
                    exhaustive: true,
                });
            }
            ea = pi;
            eb = pj;
        }
        if (alo < ea || blo < eb) {
            _.stack.push(Job{
                alo: @intCast(alo),
                ahi: @intCast(ea),
                blo: @intCast(blo),
                bhi: @intCast(eb),
                probe: @intCast(LINE_PROBE),
                exhaustive: true,
            });
        }
        return true;
    }

    fn run(*_, changed_a: []bool, changed_b: []bool) {
        _.stack.clear();
        _.stack.push(Job{
            alo: 0,
            ahi: @intCast(_.a.len),
            blo: 0,
            bhi: @intCast(_.b.len),
            probe: @intCast(LINE_PROBE),
            exhaustive: true,
        });

        while (job := _.stack.pop()) {
            let alo = @as(usize, job.alo);
            let ahi = @as(usize, job.ahi);
            let blo = @as(usize, job.blo);
            let bhi = @as(usize, job.bhi);
            const probe = @as(usize, job.probe);
            const exhaustive = job.exhaustive;

            const p = commonPrefixU32(_.a[alo..ahi], _.b[blo..bhi]);
            alo += p;
            blo += p;
            const s = commonSuffixU32(_.a[alo..ahi], _.b[blo..bhi]);
            ahi -= s;
            bhi -= s;

            if (alo == ahi) {
                @memset(changed_b[blo..bhi], true);
                continue;
            }
            if (blo == bhi) {
                @memset(changed_a[alo..ahi], true);
                continue;
            }
            if (ahi - alo == 1) {
                const x = _.a[alo];
                @memset(changed_b[blo..bhi], true);
                let found = false;
                let j: usize = blo;
                while (j < bhi) : (j += 1) {
                    if (_.b[j] == x) {
                        changed_b[j] = false;
                        found = true;
                        break;
                    }
                }
                if (!found) changed_a[alo] = true;
                continue;
            }
            if (bhi - blo == 1) {
                const y = _.b[blo];
                @memset(changed_a[alo..ahi], true);
                let found = false;
                let i: usize = alo;
                while (i < ahi) : (i += 1) {
                    if (_.a[i] == y) {
                        changed_a[i] = false;
                        found = true;
                        break;
                    }
                }
                if (!found) changed_b[blo] = true;
                continue;
            }
            if (_.work_left <= 0) {
                @memset(changed_a[alo..ahi], true);
                @memset(changed_b[blo..bhi], true);
                continue;
            }

            let res = _.middle(alo, ahi, blo, bhi, probe);
            if (res.is_exact) {
                const half = (res.distance + 1) / 2;
                _.work_left -= @as(isize, @intCast((half + 1) * (half + 2 - (res.distance % 2))));
                if ((res.at.x != alo || res.at.y != blo) && (res.at.x != ahi || res.at.y != bhi)) {
                    _.stack.push(Job{
                        alo: @intCast(alo),
                        ahi: @intCast(res.at.x),
                        blo: @intCast(blo),
                        bhi: @intCast(res.at.y),
                        probe: @intCast(probe),
                        exhaustive: exhaustive,
                    });
                    _.stack.push(Job{
                        alo: @intCast(res.at.x),
                        ahi: @intCast(ahi),
                        blo: @intCast(res.at.y),
                        bhi: @intCast(bhi),
                        probe: @intCast(probe),
                        exhaustive: exhaustive,
                    });
                    continue;
                }
            } else {
                _.work_left -= inVain(probe);
                const deep = _.secondDepth(alo, ahi, blo, bhi, probe, exhaustive);
                if (deep > probe) {
                    res = _.middle(alo, ahi, blo, bhi, deep);
                    if (res.is_exact) {
                        const half = (res.distance + 1) / 2;
                        _.work_left -= @as(isize, @intCast((half + 1) * (half + 2 - (res.distance % 2))));
                        if ((res.at.x != alo || res.at.y != blo) && (res.at.x != ahi || res.at.y != bhi)) {
                            _.stack.push(Job{
                                alo: @intCast(alo),
                                ahi: @intCast(res.at.x),
                                blo: @intCast(blo),
                                bhi: @intCast(res.at.y),
                                probe: @intCast(probe),
                                exhaustive: exhaustive,
                            });
                            _.stack.push(Job{
                                alo: @intCast(res.at.x),
                                ahi: @intCast(ahi),
                                blo: @intCast(res.at.y),
                                bhi: @intCast(bhi),
                                probe: @intCast(probe),
                                exhaustive: exhaustive,
                            });
                            continue;
                        }
                    } else {
                        _.work_left -= inVain(deep);
                    }
                }
            }

            if (exhaustive && _.splitAtAnchors(alo, ahi, blo, bhi)) {
                continue;
            }

            const f = res.at;
            const r = res.rev_at;
            const f_inside = (f.x != alo || f.y != blo) && (f.x != ahi || f.y != bhi);
            const r_inside = (r.x != alo || r.y != blo) && (r.x != ahi || r.y != bhi);
            const in_order = f.x <= r.x && f.y <= r.y && (f.x != r.x || f.y != r.y);
            const forward_prog = (f.x - alo) + (f.y - blo);
            const reverse_prog = (ahi - r.x) + (bhi - r.y);

            let cuts: [4]Point = [
                Point{ x: alo, y: blo },
                Point{ x: alo, y: blo },
                Point{ x: alo, y: blo },
                Point{ x: alo, y: blo },
            ];
            let ncuts: usize = 1;
            if (f_inside && (in_order || _.drop_left > 0 || forward_prog >= reverse_prog)) {
                cuts[ncuts] = f;
                ncuts += 1;
                if (!in_order) {
                    _.drop_left -= @as(isize, @intCast(reverse_prog));
                }
            }
            if (r_inside && (ncuts == 1 || in_order)) {
                cuts[ncuts] = r;
                ncuts += 1;
            }
            if (ncuts == 1) {
                @memset(changed_a[alo..ahi], true);
                @memset(changed_b[blo..bhi], true);
                continue;
            }
            cuts[ncuts] = Point{ x: ahi, y: bhi };
            const next_probe = @max(MIN_PROBE, probe / 2);
            let c: usize = 0;
            while (c < ncuts) : (c += 1) {
                _.stack.push(Job{
                    alo: @intCast(cuts[c].x),
                    ahi: @intCast(cuts[c + 1].x),
                    blo: @intCast(cuts[c].y),
                    bhi: @intCast(cuts[c + 1].y),
                    probe: @intCast(next_probe),
                    exhaustive: false,
                });
            }
        }
    }
}

/// Bounded bidirectional Myers search on dense `u32` token sequences.
pub fn searchBounded(a: []const u32, b: []const u32, changed_a: []bool, changed_b: []bool) {
    if (a.len >= MAX_LEN || b.len >= MAX_LEN) {
        @memset(changed_a, true);
        @memset(changed_b, true);
        return;
    }
    let runner = MyersRunner.init(a, b);
    runner.run(changed_a, changed_b);
}
