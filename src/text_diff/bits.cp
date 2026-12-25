// Source: bun-v1.5.0 src/text_diff/bits.rs | Eco: standalone
//! For a box with many edits: its edit distance, where its minimal diffs run, and how far a given number of edits gets.
//! LCS table computed in strips of 256 columns (Hyyro 2004).

pub const WORDS: usize = 4;
pub const STRIP: usize = 64 * WORDS;
pub type Row = [WORDS]u64;

const MAX_U64: u64 = std.math.maxInt(u64);
const ONES: Row = [MAX_U64, MAX_U64, MAX_U64, MAX_U64];
const ZEROS: Row = [0, 0, 0, 0];
const MASKS: usize = 2 * STRIP;
const SETUP_BLOCKS: usize = 2;
const BAND: usize = WORDS + 4;

struct Strip { first: u32, end: u32, start: u32, lcs_top: u32 }

pub union(enum) Pass {
    Within: usize,
    Beyond: usize,
}

pub struct Point { x: usize, y: usize }
struct RowPair { v: Row, out: Row }
struct CarryOut { sum: u64, carry: bool }

struct PodVec<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): PodVec<T> { return PodVec<T>{ ptr: null, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn clear(*_) { _.len_val = 0; }

    fn asSlice(): []const T {
        if (_.len_val == 0) { let empty_arr: [0]T = undefined; return empty_arr[0..0]; }
        return unsafe { _.ptr.?[0.._.len_val] };
    }

    fn asMutSlice(*_): []T {
        if (_.len_val == 0) { let empty_arr: [0]T = undefined; return empty_arr[0..0]; }
        return unsafe { _.ptr.?[0.._.len_val] };
    }

    fn push(*_, item: T) {
        if (_.len_val >= _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
            unsafe {
                const alloc = std.heap.c_allocator;
                const buf = if (_.cap_val == 0) alloc.alloc(T, new_cap) catch @panic("OOM") else alloc.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = buf.ptr;
                _.cap_val = buf.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = item; }
        _.len_val += 1;
    }

    fn resizeFill(*_, new_len: usize, fill: T) {
        if (new_len > _.cap_val) {
            unsafe {
                const alloc = std.heap.c_allocator;
                const buf = if (_.cap_val == 0) alloc.alloc(T, new_len) catch @panic("OOM") else alloc.realloc(_.ptr.?[0.._.cap_val], new_len) catch @panic("OOM");
                _.ptr = buf.ptr;
                _.cap_val = buf.len;
            }
        }
        while (_.len_val < new_len) : (_.len_val += 1) { unsafe { _.ptr.?[_.len_val] = fill; } }
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { std.heap.c_allocator.free(_.ptr.?[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

type MaskTable = [MASKS]Row;

struct Masks {
    ptr: (*MaskTable!)? = null,

    static fn init(): Masks {
        unsafe {
            const tbl = std.heap.c_allocator.create(MaskTable) catch @panic("OOM");
            @memset(tbl, ZEROS);
            return Masks{ ptr: tbl };
        }
    }
    fn table(*_): *MaskTable! { return _.ptr.?; }
    fn tableConst(): *const MaskTable! { return _.ptr.?; }
    ~init() {
        if (p := _.ptr) { unsafe { std.heap.c_allocator.destroy(p); } _.ptr = null; }
    }
}

inline fn carryingAdd(a: u64, b: u64, carry_in: bool): CarryOut {
    const r1 = @addWithOverflow(a, b);
    const r2 = @addWithOverflow(r1[0], @as(u64, if (carry_in) 1 else 0));
    return CarryOut{ sum: r2[0], carry: (r1[1] != 0) || (r2[1] != 0) };
}

inline fn step(v: *Row, mask: *const Row, carries_in: *u64, carries_out: *u64): Row {
    let hit: Row = ZEROS;
    let w: usize = 0;
    while (w < WORDS) : (w += 1) { hit[w] = v.*[w] & mask.*[w]; }
    let sum: Row = ZEROS;
    const cin_val: u128 = @as(u128, carries_in.*);
    const first_add = @addWithOverflow((@as(u128, hit[0]) << 64) | cin_val, (@as(u128, v.*[0]) << 64) | cin_val);
    carries_in.* = @as(u64, @truncate(first_add[0]));
    sum[0] = @as(u64, @truncate(first_add[0] >> 64));
    let carry: bool = first_add[1] != 0;
    w = 1;
    while (w < WORDS) : (w += 1) {
        const res = carryingAdd(hit[w], v.*[w], carry);
        sum[w] = res.sum;
        carry = res.carry;
    }
    const cout_res = carryingAdd(carries_out.*, carries_out.*, carry);
    carries_out.* = cout_res.sum;
    w = 0;
    while (w < WORDS) : (w += 1) { v.*[w] = (v.*[w] ^ hit[w]) | sum[w]; }
    return sum;
}

fn block(v: *Row, rows: []const u32, slot: []const u16, masks: *const MaskTable!, carries_in_init: u64): u64 {
    let of_row: [64]*const Row! = undefined;
    let idx: usize = 0;
    while (idx < rows.len) : (idx += 1) {
        const s_idx = @as(usize, slot[@as(usize, rows[idx])]) % MASKS;
        of_row[idx] = unsafe { &masks.*[s_idx] };
    }
    let row = v.*;
    let carries_in = carries_in_init;
    let out: u64 = 0;
    idx = 0;
    while (idx < rows.len) : (idx += 1) {
        const m_row = unsafe { of_row[idx].* };
        * = step(&row, &m_row, &carries_in, &out);
    }
    v.* = row;
    const shift: u6 = @as(u6, @truncate(64 - rows.len));
    return if (rows.len == 0) 0 else (out << shift);
}

fn zerosBefore(v: *const Row, column: usize): usize {
    const whole = column / 64;
    const rest = column % 64;
    let part: u64 = 0;
    if (whole < WORDS) {
        const sh: u6 = @as(u6, @truncate(rest));
        part = (~v.*[whole]) & ~(MAX_U64 << sh);
    }
    let zeros: u32 = 0;
    let w: usize = 0;
    while (w < whole) : (w += 1) { zeros += @as(u32, @popCount(~v.*[w])); }
    return @as(usize, zeros + @as(u32, @popCount(part)));
}

fn divCeil(a: usize, b: usize): usize { return if (a == 0) 0 else (a - 1) / b + 1; }
pub fn outOfReach(budget: usize): usize { return budget / (if (WORDS < 1 + SETUP_BLOCKS) WORDS else 1 + SETUP_BLOCKS) + 1; }
fn topOfBlock(y: usize): usize { return (y - 1) / 64 * 64; }

pub struct Level {
    lo: i32 = 0,
    hi: i32 = 0,
    from_x: i32 = 0,
    to_x: i32 = 0,
    fn isShared(): bool { return _.lo == _.hi && _.from_x <= _.to_x; }
}

struct At { x: usize, y: usize, edits: usize }

fn editLo(at: *At, axis_x: bool, half: usize, lo_half: *At, corridor: []Level) {
    corridor[at.edits].lo = @as(i32, @intCast(at.x)) - @as(i32, @intCast(at.y));
    const ax: i32 = @as(i32, @intCast(at.x));
    if (ax > corridor[at.edits].from_x) corridor[at.edits].from_x = ax;
    at.edits -= 1;
    if (axis_x) { at.x -= 1; } else { at.y -= 1; }
    const nx: i32 = @as(i32, @intCast(at.x));
    if (nx < corridor[at.edits].to_x) corridor[at.edits].to_x = nx;
    if (at.edits == half) lo_half.* = at.*;
}

fn editHi(at: *At, axis_x: bool, half: usize, hi_half: *At, corridor: []Level) {
    corridor[at.edits].hi = @as(i32, @intCast(at.x)) - @as(i32, @intCast(at.y));
    const ax: i32 = @as(i32, @intCast(at.x));
    if (ax > corridor[at.edits].from_x) corridor[at.edits].from_x = ax;
    at.edits -= 1;
    if (axis_x) { at.x -= 1; } else { at.y -= 1; }
    const nx: i32 = @as(i32, @intCast(at.x));
    if (nx < corridor[at.edits].to_x) corridor[at.edits].to_x = nx;
    if (at.edits == half) hi_half.* = at.*;
}

fn commonPrefixU32(a: []const u32, b: []const u32): usize {
    const n = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < n && a[i] == b[i]) : (i += 1) {}
    return i;
}

pub struct Bits {
    loaded: usize?,
    slot: PodVec<u16>,
    masks: Masks,
    elements: PodVec<u32>,
    strips: PodVec<Strip>,
    carries: PodVec<u64>,
    saved: PodVec<Row>,
    rows: PodVec<RowPair>,

    static fn init(): Bits {
        return Bits{
            loaded: null, slot: PodVec<u16>.init(), masks: Masks.init(), elements: PodVec<u32>.init(),
            strips: PodVec<Strip>.init(), carries: PodVec<u64>.init(), saved: PodVec<Row>.init(), rows: PodVec<RowPair>.init(),
        };
    }

    fn reserveIds(*_, ids: usize) { if (_.slot.len() < ids) _.slot.resizeFill(ids, 0); }
    fn clear(*_) { _.loaded = null; _.strips.clear(); _.carries.clear(); _.saved.clear(); }

    fn loadMasks(*_, s: usize, columns: []const u32) {
        if (prev := _.loaded) { if (prev == s) return; }
        _.loaded = s;
        let slot_slice = _.slot.asMutSlice();
        for (id of _.elements.asSlice()) { slot_slice[@as(usize, id)] = 0; }
        _.elements.clear();
        const tbl = _.masks.table();
        let i: usize = 0;
        while (i < columns.len) : (i += 1) {
            const eid = @as(usize, columns[i]);
            if (slot_slice[eid] == 0) {
                _.elements.push(columns[i]);
                slot_slice[eid] = @as(u16, @intCast(_.elements.len()));
                unsafe { tbl.*[@as(usize, slot_slice[eid]) % MASKS] = ZEROS; }
            }
            const m_idx = @as(usize, slot_slice[eid]) % MASKS;
            const sh: u6 = @as(u6, @truncate(i % 64));
            unsafe { tbl.*[m_idx][i / 64 % WORDS] |= @as(u64, 1) << sh; }
        }
    }

    fn carriesInto(s: usize, at: u32): u64 {
        if (s == 0) return 0;
        const left = _.strips.asSlice()[s - 1];
        return if (at < left.end) _.carries.asSlice()[@as(usize, left.start + at - left.first)] else 0;
    }

    fn guess(*_, a: []const u32, b: []const u32, limit: usize): usize {
        const blocks = divCeil(b.len, 64);
        _.clear();
        let first: usize = 0;
        let lcs_top: usize = 0;
        let lcs_end: usize = 0;
        let s: usize = 0;
        while (s * STRIP < a.len) : (s += 1) {
            const x0 = s * STRIP;
            const x1 = if (x0 + STRIP < a.len) x0 + STRIP else a.len;
            const carries_start = _.carries.len();
            const end_blk = if (first + BAND < blocks) first + BAND else blocks;
            _.loadMasks(s, a[x0..x1]);
            let v: Row = ONES;
            let lcs = lcs_top;
            let at: u32 = @as(u32, @intCast(first));
            const end_u32: u32 = @as(u32, @intCast(end_blk));
            let cheapest_cost: usize = std.math.maxInt(usize);
            let cheapest_y: usize = 0;
            while (at < end_u32) {
                _.saved.push(v);
                const y0 = @as(usize, at) * 64;
                const y1 = if (y0 + 64 < b.len) y0 + 64 else b.len;
                const out = block(&v, b[y0..y1], _.slot.asSlice(), _.masks.tableConst(), _.carriesInto(s, at));
                _.carries.push(out);
                lcs += @as(usize, @popCount(out));
                at += 1;
                const cost = x1 + y1 - 2 * lcs;
                if (cost < cheapest_cost || (cost == cheapest_cost && y1 < cheapest_y)) {
                    cheapest_cost = cost;
                    cheapest_y = y1;
                }
                lcs_end = lcs;
            }
            _.strips.push(Strip{ first: @as(u32, @intCast(first)), end: at, start: @as(u32, @intCast(carries_start)), lcs_top: @as(u32, @intCast(lcs_top)) });
            if (cheapest_cost > limit) return limit;
            const blk_y = cheapest_y / 64;
            const next = if (blk_y > 0) blk_y - 1 else 0;
            const c_slice = _.carries.asSlice();
            let ci: usize = 0;
            while (ci < next - first) : (ci += 1) { lcs_top += @as(usize, @popCount(c_slice[carries_start + ci])); }
            first = next;
        }
        const total = a.len + b.len - 2 * lcs_end;
        return if (limit < total) limit else total;
    }

    fn forward(*_, a: []const u32, b: []const u32, bound: usize): Pass {
        std.debug.assert(a.len >= b.len && a.len > 0);
        const delta = a.len - b.len;
        std.debug.assert(bound >= delta);
        const blocks = divCeil(b.len, 64);
        _.clear();
        let first: usize = 0;
        let lcs_top: usize = 0;
        let edits: usize = delta;
        let s: usize = 0;
        while (s * STRIP < a.len) : (s += 1) {
            const x0 = s * STRIP;
            const x1 = if (x0 + STRIP < a.len) x0 + STRIP else a.len;
            const carries_start = _.carries.len();
            const cand_end = (x1 + (bound - delta) / 2) / 64 + 1;
            const end_blk = if (cand_end < blocks) cand_end else blocks;
            _.loadMasks(s, a[x0..x1]);
            let v: Row = ONES;
            let lcs = lcs_top;
            let at: u32 = @as(u32, @intCast(first));
            const end_u32: u32 = @as(u32, @intCast(end_blk));
            while (at < end_u32) {
                _.saved.push(v);
                const y0 = @as(usize, at) * 64;
                const y1 = if (y0 + 64 < b.len) y0 + 64 else b.len;
                const out = block(&v, b[y0..y1], _.slot.asSlice(), _.masks.tableConst(), _.carriesInto(s, at));
                _.carries.push(out);
                lcs += @as(usize, @popCount(out));
                at += 1;
                if (y1 + delta >= x1 && 2 * (y1 - lcs) + delta > bound) break;
            }
            _.strips.push(Strip{ first: @as(u32, @intCast(first)), end: at, start: @as(u32, @intCast(carries_start)), lcs_top: @as(u32, @intCast(lcs_top)) });
            let c = carries_start;
            let next = first;
            let cur_lcs = lcs_top;
            const c_slice = _.carries.asSlice();
            while ((next + 1) * 64 + delta <= x1) {
                cur_lcs += @as(usize, @popCount(c_slice[c]));
                c += 1;
                next += 1;
                if (2 * (x1 - cur_lcs) > bound + delta) { first = next; lcs_top = cur_lcs; }
            }
            if (x1 >= delta) {
                const rest = x1 - delta - next * 64;
                if (rest > 0) {
                    const sh: u6 = @as(u6, @truncate(64 - rest));
                    cur_lcs += @as(usize, @popCount(c_slice[c] >> sh));
                }
                edits = 2 * (x1 - cur_lcs) - delta;
                if (edits > bound) return Pass{ Beyond: x1 };
            }
        }
        return Pass{ Within: edits };
    }

    fn reach(*_, a: []const u32, b: []const u32, edits: usize, budget: *usize): Point? {
        const blocks = divCeil(b.len, 64);
        _.clear();
        let first: usize = 0;
        let lcs_top: usize = 0;
        let last_row = edits;
        let reached = edits;
        let s: usize = 0;
        while (s * STRIP < a.len) : (s += 1) {
            const x0 = s * STRIP;
            const x1 = if (x0 + STRIP < a.len) x0 + STRIP else a.len;
            const carries_start = _.carries.len();
            _.loadMasks(s, a[x0..x1]);
            let v: Row = ONES;
            let lcs = lcs_top;
            let at: u32 = @as(u32, @intCast(first));
            const end_u32: u32 = @as(u32, @intCast(blocks));
            while (at < end_u32) {
                _.saved.push(v);
                const y0 = @as(usize, at) * 64;
                const y1 = if (y0 + 64 < b.len) y0 + 64 else b.len;
                const out = block(&v, b[y0..y1], _.slot.asSlice(), _.masks.tableConst(), _.carriesInto(s, at));
                _.carries.push(out);
                lcs += @as(usize, @popCount(out));
                at += 1;
                let x = (s + 1) * STRIP;
                let cur_lcs = lcs;
                let enough = y1 >= last_row;
                let w: usize = WORDS;
                while (w > 0) {
                    w -= 1;
                    const word = v[w];
                    if (!(x + y1 > edits + 2 * cur_lcs + @as(usize, @popCount(word)))) enough = false;
                    x -= 64;
                    cur_lcs -= @as(usize, @popCount(~word));
                    if (x + y1 <= edits + 2 * cur_lcs && x + y1 > reached) reached = x + y1;
                }
                if (enough) break;
            }
            _.strips.push(Strip{ first: @as(u32, @intCast(first)), end: at, start: @as(u32, @intCast(carries_start)), lcs_top: @as(u32, @intCast(lcs_top)) });
            const visited_len = _.carries.len() - carries_start;
            const cost = (visited_len + SETUP_BLOCKS) * 64 * WORDS;
            if (budget.* < cost) return null;
            budget.* -= cost;
            let y = first * 64;
            let cur_lcs = lcs_top;
            let has_next: bool = false;
            let next_first: usize = 0;
            let next_lcs: usize = 0;
            const c_slice = _.carries.asSlice();
            let vi: usize = 0;
            while (vi < visited_len) : (vi += 1) {
                const grows = @as(usize, @popCount(c_slice[carries_start + vi]));
                if (x1 + y <= edits + 2 * cur_lcs + grows) {
                    if (!has_next) { has_next = true; next_first = y / 64; next_lcs = cur_lcs; }
                    last_row = y + 64;
                }
                y += 64;
                cur_lcs += grows;
            }
            if (!has_next) break;
            first = next_first;
            lcs_top = next_lcs;
        }
        return _.bestPoint(a, b, edits, reached);
    }

    fn excessAt(sum: usize, y: usize, lcs: usize, v: *const Row, x0: usize, x1: usize, edits: usize): usize {
        let x = if (sum > y) sum - y else 0;
        if (x < x0) x = x0;
        if (x > x1) x = x1;
        const limit_val = edits + 2 * (lcs + zerosBefore(v, x - x0));
        return if (x + y > limit_val) (x + y) - limit_val else 0;
    }

    fn bestPoint(*_, a: []const u32, b: []const u32, edits: usize, reached: usize): Point {
        const aligned = (reached - edits) & ~@as(usize, 1);
        let sum = edits + (if (aligned > 2) aligned - 2 else 0);
        let best_x = if (edits > b.len) edits - b.len else 0;
        let s: usize = 0;
        while (s < _.strips.len()) : (s += 1) {
            const x0 = s * STRIP;
            const x1 = if (x0 + STRIP < a.len) x0 + STRIP else a.len;
            const st = _.strips.asSlice()[s];
            let lcs_below = @as(usize, st.lcs_top);
            let at = st.first;
            while (at < st.end) : (at += 1) {
                const top = @as(usize, at) * 64;
                const last = if (top + 64 < b.len) top + 64 else b.len;
                let v = _.rowAbove(s, at);
                let carries = _.carriesInto(s, at);
                let lcs = lcs_below;
                lcs_below += @as(usize, @popCount(carries));
                if (sum < x0 + top || sum > x1 + last) continue;
                let skip = _.excessAt(sum, top, lcs, &v, x0, x1, edits) / 2;
                if (skip > last - top) continue;
                _.loadMasks(s, a[x0..x1]);
                const tbl = _.masks.tableConst();
                const slot_slice = _.slot.asSlice();
                let y = top + 1;
                while (y <= last) : (y += 1) {
                    lcs += @as(usize, carries >> 63);
                    const m_row = unsafe { tbl.*[@as(usize, slot_slice[@as(usize, b[y - 1])]) % MASKS] };
                    let dummy_out: u64 = 0;
                    * = step(&v, &m_row, &carries, &dummy_out);
                    if (skip > 0) { skip -= 1; if (skip > 0) continue; }
                    const s2 = sum + 2;
                    if (s2 >= x0 + y + 1 && s2 <= x1 + y && _.excessAt(s2, y, lcs, &v, x0, x1, edits) == 0) {
                        sum = s2;
                        best_x = sum - y;
                    } else if (sum < best_x + y && sum >= x0 + y + 1 && sum <= x1 + y && _.excessAt(sum, y, lcs, &v, x0, x1, edits) == 0) {
                        best_x = sum - y;
                    } else {
                        skip = _.excessAt(sum, y, lcs, &v, x0, x1, edits) / 2;
                    }
                }
            }
        }
        std.debug.assert(sum < a.len + b.len);
        return Point{ x: best_x, y: sum - best_x };
    }

    fn rowAbove(s: usize, at: u32): Row {
        const st = _.strips.asSlice()[s];
        return _.saved.asSlice()[@as(usize, st.start + at - st.first)];
    }

    fn fillRows(*_, b: []const u32, s: usize, top: usize, last: usize) {
        std.debug.assert((top % 64) == 0 && top < last && last <= top + 64);
        const at: u32 = @as(u32, @intCast(top / 64));
        let v = _.rowAbove(s, at);
        let carries_in = _.carriesInto(s, at);
        _.rows.clear();
        _.rows.push(RowPair{ v: v, out: ZEROS });
        const tbl = _.masks.tableConst();
        const slot_slice = _.slot.asSlice();
        let i = top;
        while (i < last) : (i += 1) {
            const m_row = unsafe { tbl.*[@as(usize, slot_slice[@as(usize, b[i])]) % MASKS] };
            const old = v;
            let dummy_out: u64 = 0;
            const sum = step(&v, &m_row, &carries_in, &dummy_out);
            let out: Row = ZEROS;
            let w: usize = 0;
            while (w < WORDS) : (w += 1) { out[w] = old[w] & (m_row[w] | ~sum[w]); }
            _.rows.push(RowPair{ v: v, out: out });
        }
    }

    fn trace(*_, a: []const u32, b: []const u32, half: usize, high: bool, corridor: []Level): Point {
        const distance = corridor.len - 1;
        let ci: usize = 0;
        while (ci < corridor.len) : (ci += 1) {
            corridor[ci] = Level{ lo: 0, hi: 0, from_x: 0, to_x: @as(i32, @intCast(a.len)) };
        }
        const end_at = At{ x: a.len, y: b.len, edits: distance };
        let lo = end_at;
        let hi = end_at;
        let lo_half = end_at;
        let hi_half = end_at;
        let s = _.strips.len();
        while (s > 0) {
            s -= 1;
            const x0 = s * STRIP;
            const x1 = if (x0 + STRIP < a.len) x0 + STRIP else a.len;
            const strip_top = @as(usize, _.strips.asSlice()[s].first) * 64;
            _.loadMasks(s, a[x0..x1]);
            while (true) {
                const ly = if (lo.x > x0) lo.y else 0;
                const hy = if (hi.x > x0) hi.y else 0;
                const last = if (ly > hy) ly else hy;
                if (last <= strip_top) break;
                const top = topOfBlock(last);
                _.fillRows(b, s, top, last);
                const r_slice = _.rows.asSlice();
                while (lo.x > x0 && lo.y > top) {
                    const i = lo.x - x0 - 1;
                    const sh: u6 = @as(u6, @truncate(i % 64));
                    if (((r_slice[lo.y - top].v[i / 64 % WORDS] >> sh) & 1) != 0) {
                        editLo(&lo, true, half, &lo_half, corridor);
                    } else if (a[lo.x - 1] == b[lo.y - 1]) {
                        lo.x -= 1; lo.y -= 1;
                    } else {
                        editLo(&lo, false, half, &lo_half, corridor);
                    }
                }
                while (hi.x > x0 && hi.y > top) {
                    const i = hi.x - x0 - 1;
                    const sh: u6 = @as(u6, @truncate(i % 64));
                    if (((r_slice[hi.y - top].out[i / 64 % WORDS] >> sh) & 1) == 0) {
                        editHi(&hi, false, half, &hi_half, corridor);
                    } else if (a[hi.x - 1] == b[hi.y - 1]) {
                        hi.x -= 1; hi.y -= 1;
                    } else {
                        editHi(&hi, true, half, &hi_half, corridor);
                    }
                }
            }
            while (lo.x > x0) { editLo(&lo, true, half, &lo_half, corridor); }
            while (hi.x > x0) { editHi(&hi, true, half, &hi_half, corridor); }
        }
        while (lo.y > 0) { editLo(&lo, false, half, &lo_half, corridor); }
        while (hi.y > 0) { editHi(&hi, false, half, &hi_half, corridor); }
        std.debug.assert(lo.edits == 0 && hi.edits == 0);
        const start_pt = if (high) hi_half else lo_half;
        return _.furthest(a, b, start_pt.x, start_pt.y);
    }

    fn furthest(*_, a: []const u32, b: []const u32, x_init: usize, y_init: usize): Point {
        let x = x_init;
        let y = y_init;
        while (true) {
            const same = commonPrefixU32(a[x..], b[y..]);
            x += same;
            y += same;
            if (x == a.len || y == b.len) return Point{ x: x, y: y };
            const s = x / STRIP;
            const st = _.strips.asSlice()[s];
            const se_raw = @as(usize, st.end) * 64;
            const strip_end = if (se_raw < b.len) se_raw else b.len;
            if (y < @as(usize, st.first) * 64 || y >= strip_end) return Point{ x: x, y: y };
            const x0 = s * STRIP;
            const x1 = if (x0 + STRIP < a.len) x0 + STRIP else a.len;
            const top = topOfBlock(y + 1);
            const last = if (top + 64 < strip_end) top + 64 else strip_end;
            _.loadMasks(s, a[x0..x1]);
            _.fillRows(b, s, top, last);
            const r_slice = _.rows.asSlice();
            while (x < x1 && y < last) {
                const i = x - x0;
                const w = i / 64 % WORDS;
                const sh: u6 = @as(u6, @truncate(i % 64));
                const across = ((~r_slice[y - top].v[w]) >> sh) & 1;
                const down = (r_slice[y + 1 - top].out[w] >> sh) & 1;
                if (across + down == 0) return Point{ x: x, y: y };
                x += 1;
                y += 1;
            }
        }
    }

    ~init() {
        _.slot.~init(); _.masks.~init(); _.elements.~init(); _.strips.~init();
        _.carries.~init(); _.saved.~init(); _.rows.~init();
    }
}

fn testStepCarries(): bool {
    const hi_bit: u64 = @as(u64, 1) << 63;
    const magic: u64 = (@as(u64, 0x9E37_79B9) << 32) | @as(u64, 0x7F4A_7C15);
    const words_to_try: [5]u64 = [0, 1, hi_bit, MAX_U64, magic];
    const pows: [4]usize = [1, 5, 25, 1];
    let n: usize = 0;
    while (n < 125 * 125 * 5) : (n += 1) {
        const i = n % 125;
        const j = (n / 125) % 125;
        const c_idx = n / 15625;
        let before: Row = ZEROS;
        let mask: Row = ZEROS;
        let w: usize = 0;
        while (w < WORDS) : (w += 1) {
            before[w] = words_to_try[(i / pows[w]) % 5];
            mask[w] = words_to_try[(j / pows[w]) % 5];
        }
        const carries = words_to_try[c_idx];
        let v = before;
        let cin = carries;
        let cout = carries;
        const sum = step(&v, &mask, &cin, &cout);
        let carry: u128 = @as(u128, carries >> 63);
        w = 0;
        while (w < WORDS) : (w += 1) {
            const wide = @as(u128, before[w] & mask[w]) + @as(u128, before[w]) + carry;
            if (sum[w] != @as(u64, @truncate(wide))) return false;
            if (v[w] != ((before[w] & ~mask[w]) | sum[w])) return false;
            carry = wide >> 64;
        }
        if (cin != (carries << 1) || cout != ((carries << 1) | @as(u64, @truncate(carry)))) return false;
    }
    return true;
}
