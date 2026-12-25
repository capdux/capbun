// Source: bun-v1.5.0 src/text_diff/lines.rs | Eco: standalone
import std from "std";
import * as vec_mod from "./vec.cp";
import * as core_mod from "./core.cp";

const DiffVec = vec_mod.DiffVec;
const CodeUnits = vec_mod.CodeUnits;
const Hunk = core_mod.Hunk;

pub const UNKNOWN: u32 = std.math.maxInt(u32);
pub const LONG_LINE: usize = 256;

pub fn countNewlines(text: CodeUnits): usize {
    let total: usize = 0;
    switch (text) {
        .latin1 s => {
            let i: usize = 0;
            while (i < s.len) : (i += 1) {
                if (s[i] == '\n') total += 1;
            }
        },
        .utf16 s => {
            let i: usize = 0;
            while (i < s.len) : (i += 1) {
                if (s[i] == 0x0A) total += 1;
            }
        },
    }
    return total;
}

pub fn countLines(text: CodeUnits): usize {
    const n = text.len();
    if (n == 0) return 0;
    const unterminated: usize = if (text.at(n - 1) != 0x0A) 1 else 0;
    return countNewlines(text) + unterminated;
}

/// The index just after the `\n` ending the line starting at `at`, or `text.len()`.
pub fn lineEnd(text: CodeUnits, at: usize): usize {
    if (idx := vec_mod.indexOfByte(text, at, '\n')) {
        return idx + 1;
    }
    return text.len();
}

/// The index just after the last `\n` before `at`, or `0`.
pub fn lineStart(text: CodeUnits, at: usize): usize {
    if (idx := vec_mod.lastIndexOfByte(text, at, '\n')) {
        return idx + 1;
    }
    return 0;
}

/// The length of the common line prefix of `a` and `b`.
pub fn lineCommonHead(a: CodeUnits, b: CodeUnits): usize {
    const head = vec_mod.commonPrefixUnits(a, b);
    const max_len = @max(a.len(), b.len());
    if (head < max_len) {
        return lineStart(a, head);
    }
    return head;
}

pub struct LineRange {
    start: usize,
    end: usize,

    fn len(): usize {
        return _.end - _.start;
    }
}

pub struct Lines {
    text: CodeUnits,
    units: usize,
    count: usize,
    starts: DiffVec<u32>,

    static fn init(text: CodeUnits, lo: usize, hi: usize): Lines {
        let starts = DiffVec<u32>.withCapacity(16);
        let at = lo;
        starts.push(@intCast(at));
        while (at < hi && (at - lo) >= LONG_LINE * (starts.len() - 1)) {
            at = lineEnd(text, at);
            if (at > hi) at = hi;
            starts.push(@intCast(at));
        }
        const rest_count = if (at < hi) countLines(text.sub(at, hi)) else @as(usize, 0);
        const count = (starts.len() - 1) + rest_count;
        starts.resize(count + 4, UNKNOWN);
        return Lines{
            text: text,
            units: hi - lo,
            count: count,
            starts: move starts,
        };
    }

    fn setStart(*_, line: usize, start_pos: usize) {
        if (_.starts.len() < line + 2) {
            _.starts.resize(2 * line + 2, UNKNOWN);
        }
        _.starts.set(line, @intCast(start_pos));
    }

    fn get(*_, line: usize): LineRange {
        const start = @as(usize, _.starts.get(line));
        if (_.starts.get(line + 1) == UNKNOWN) {
            _.setStart(line + 1, lineEnd(_.text, start));
        }
        return LineRange{
            start: start,
            end: @as(usize, _.starts.get(line + 1)),
        };
    }

    fn findAll(*_) {
        let known: usize = 0;
        while (known <= _.count && _.starts.get(known) != UNKNOWN) : (known += 1) {}
        if (known == 0) return;
        const start_pos = @as(usize, _.starts.get(known - 1));
        const end_pos = @as(usize, _.starts.get(0)) + _.units;
        let write_idx = known;
        let cur = start_pos;
        while (cur < end_pos && write_idx <= _.count) {
            if (nl := vec_mod.indexOfByte(_.text, cur, '\n')) {
                if (nl < end_pos) {
                    cur = nl + 1;
                    _.starts.set(write_idx, @intCast(cur));
                    write_idx += 1;
                    continue;
                }
            }
            break;
        }
        _.starts.set(_.count, @intCast(end_pos));
    }

    fn offsets(*_): DiffVec<u32> {
        _.findAll();
        _.starts.truncate(_.count + 1);
        let empty_offs = DiffVec<u32>.init();
        let out_offs = move _.starts;
        _.starts = move empty_offs;
        return move out_offs;
    }

    fn takeStarts(*_): DiffVec<u32> {
        let empty_starts = DiffVec<u32>.init();
        let out_starts = move _.starts;
        _.starts = move empty_starts;
        return move out_starts;
    }
}

const ROUND_COST: usize = 20;
const COMPARE_COST: usize = 4;
const RUN_COST: usize = 16;
const ID_COST: usize = 8;
const TABLE_COST: usize = 64;
const UNITS_PER_STEP: usize = 64;

fn equalLines(a: *Lines, b: *Lines, x: usize, y: usize, work: *usize): usize {
    const in_a = a.get(x);
    const in_b = b.get(y);
    if (in_a.len() != in_b.len()) return 0;
    work.* += COMPARE_COST + in_a.len() / UNITS_PER_STEP;
    const slice_a = a.text.sub(in_a.start, in_a.end);
    const slice_b = b.text.sub(in_b.start, in_b.end);
    if (!vec_mod.isSameUnits(slice_a, slice_b)) return 0;

    const rest_a = a.text.sub(in_a.end, a.text.len());
    const rest_b = b.text.sub(in_b.end, b.text.len());
    const same = lineCommonHead(rest_a, rest_b);
    const run = 1 + countLines(a.text.sub(in_a.end, in_a.end + same));
    a.setStart(x + run, in_a.end + same);
    b.setStart(y + run, in_b.end + same);
    const next_a = a.get(x + run);
    const next_b = b.get(y + run);
    const compared = same + @min(next_a.len(), next_b.len());
    work.* += RUN_COST + compared / UNITS_PER_STEP;
    return run;
}

fn side(
    along: *Lines,
    across: *Lines,
    before: []const u32,
    now: []u32,
    shift_in: isize,
    work: *usize,
): usize {
    let shift = shift_in;
    let towards: u32 = 0;
    let i: usize = 0;
    while (i < before.len) : (i += 1) {
        const away = before[i];
        let at = if (towards > away) towards else away;
        const x = @as(usize, at);
        const y: usize = @intCast(@as(isize, @intCast(at)) + shift);
        const a0 = along.starts.get(x);
        const a1 = along.starts.get(x + 1);
        const b0 = across.starts.get(y);
        const b1 = across.starts.get(y + 1);
        if ((a1 -% a0) == (b1 -% b0) || @max(a1, b1) == UNKNOWN) {
            at += @as(u32, @intCast(equalLines(along, across, x, y, work)));
        }
        now[i] = at;
        towards = at + 1;
        shift -= 1;
    }
    return @as(usize, towards);
}

pub union(enum) Followed {
    found: DiffVec<Hunk>,
    too_far: void,
    gave_up: void,
}

fn stepsForRounds(rounds: usize, surplus: usize): usize {
    return rounds *| (rounds + surplus + ROUND_COST);
}

fn furthestPoint(points: []const u32, up: isize, down: isize, delta: isize, round: isize, off: isize): isize {
    let first: isize = 0;
    let width: isize = 0;
    let shift: isize = 0;
    if (off <= 0) {
        first = 0;
        width = up + round;
        shift = 0;
    } else {
        first = up + round + 1;
        width = down + round;
        shift = delta + off;
    }
    const abs_off = if (off < 0) -off else off;
    if (round < 0 || abs_off > width) {
        return -1;
    }
    const start = (round + 1) * (up + down + round);
    const idx: usize = @intCast(start + first + width - abs_off);
    return @as(isize, @intCast(points[idx])) + shift;
}

fn backtrack(points: []const u32, up: isize, down: isize, round_in: isize): DiffVec<Hunk> {
    const delta = up - down;
    let round = round_in;
    let hunks = DiffVec<Hunk>.withCapacity(@as(usize, @intCast(round)) + 1);
    let off: isize = 0;
    while (round > 0 || off != -delta) {
        const left_r = round - (if (off > 0) @as(isize, 1) else @as(isize, 0));
        const left_o = off - 1;
        const right_r = round - (if (off < 0) @as(isize, 1) else @as(isize, 0));
        const right_o = off + 1;
        const from_left = furthestPoint(points, up, down, delta, left_r, left_o);
        const from_right = furthestPoint(points, up, down, delta, right_r, right_o);
        const x_signed = if (from_right > from_left + 1) from_right else from_left + 1;
        const x: usize = @intCast(x_signed);
        const y: usize = @intCast(x_signed - delta - off);

        const need_new = (hunks.len() == 0) || (hunks.get(hunks.len() - 1).a_lo != x);
        if (need_new) {
            hunks.push(Hunk{ a_lo: x, a_hi: x, b_lo: y, b_hi: y });
        }
        const last_idx = hunks.len() - 1;
        let h = hunks.get(last_idx);
        if (from_left < from_right) {
            h.b_lo -= 1;
            hunks.set(last_idx, h);
            round = right_r;
            off = right_o;
        } else {
            h.a_lo -= 1;
            hunks.set(last_idx, h);
            round = left_r;
            off = left_o;
        }
    }
    hunks.reverse();
    return move hunks;
}

/// Follow equal runs directly on line texts without interning; falls back to `gave_up` if interning looks faster.
pub fn follow(a: *Lines, b: *Lines, max_edits: usize): Followed {
    const n = a.count;
    const m = b.count;
    if (n + m >= 9 && n + m <= 32) {
        return Followed{ gave_up: {} };
    }
    const up = n -| m;
    const down = m -| n;
    const surplus = up + down;
    const by_ids = ID_COST * (n + m) + (a.units + b.units) / UNITS_PER_STEP + TABLE_COST;
    const trial = by_ids / 32;
    const budget = @min(by_ids, 2 * (n + m) + (@as(usize, 1) << 21));

    if (surplus > trial && surplus <= max_edits) {
        a.findAll();
        b.findAll();
    }

    let points = DiffVec<u32>.withCapacity(surplus * 2 + 64);
    let round: usize = 0;
    let work: usize = 0;

    while (true) {
        const width = surplus + 2 * round;
        if (width > max_edits) {
            return Followed{ too_far: {} };
        }
        const start = @max(points.len(), surplus);
        points.resize(start + width + 2, 0);
        const pts = points.sliceMut();
        const before_slice = pts[start - width..start];
        const now_slice = pts[start..start + width + 2];
        const left_len = up + round;
        const left = before_slice[0..left_len];
        const right = before_slice[left_len..width];
        let below = now_slice[0..left_len + 1];
        let above = now_slice[left_len + 1..width + 2];

        const deleted = side(a, b, left, below, @intCast(round + down), *work);
        const inserted = side(b, a, right, above, @intCast(round + up), *work);
        let x = @max(deleted, (inserted + up) -| down);
        if (x < n) {
            x += equalLines(a, b, x, x + down - up, *work);
        }
        if (x >= n) {
            let found_hunks = backtrack(
                points.slice(),
                @intCast(up),
                @intCast(down),
                @intCast(round),
            );
            return Followed{ found: move found_hunks };
        }
        below[up + round] = @as(u32, @intCast(x));
        above[down + round] = @as(u32, @intCast(x + down - up));
        round += 1;
        work += width + ROUND_COST;

        if (work > trial) {
            let since: usize = 0;
            let start_x: usize = up;
            const half = round / 2;
            if (half > 0 && work > budget / 8) {
                const goal = (half + 1) * (surplus + half) + up + half;
                since = half;
                start_x = @as(usize, points.get(goal));
            }
            const numer = (round - since) * (n -| start_x);
            const denom = (x -| start_x) + 1;
            const est_rounds = @min(since + numer / denom, (max_edits - surplus) / 2);
            const expected = (stepsForRounds(est_rounds, surplus) *| work) / stepsForRounds(round, surplus);
            if (@max(expected, work) > budget) {
                return Followed{ gave_up: {} };
            }
        }
    }
}
