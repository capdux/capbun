// Source: bun-v1.5.0 src/histogram/lib.rs | Eco: standalone
//! A histogram of integers that keeps a fixed number of significant decimal digits over its whole range.
//! It backs `createHistogram()` and `monitorEventLoopDelay()` of `node:perf_hooks`.
import std from "std";
import bun from "bun";

/// What an empty histogram reports as its minimum.
const EMPTY_MIN: u64 = @as(u64, std.math.maxInt(i64));

/// The counts of 512 slots in a row: 4 KiB.
const CHUNK_LEN: usize = 512;
type Chunk = [CHUNK_LEN]u64;
type OptChunkPtr = (*Chunk!)?;

/// Owned growable array of optional heap-allocated chunks with deterministic RAII cleanup.
struct ChunkTable {
    ptr: [*]OptChunkPtr! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): ChunkTable {
        return ChunkTable{ ptr: undefined, len_val: 0, cap_val: 0 };
    }

    static fn initNulls(count: usize): ChunkTable {
        let tbl = ChunkTable.init();
        if (count > 0) {
            tbl.allocNulls(count);
        }
        return move tbl;
    }

    fn allocNulls(*_, count: usize) {
        unsafe {
            const buf = bun.handleOom(bun.default_allocator.alloc(OptChunkPtr, count));
            @memset(buf, null);
            _.ptr = buf.ptr;
            _.len_val = buf.len;
            _.cap_val = buf.len;
        }
    }

    fn isEmpty(): bool { return _.len_val == 0; }
    fn len(): usize { return _.len_val; }
    fn capacity(): usize { return _.cap_val; }

    fn get(idx: usize): (*Chunk!)? {
        if (idx >= _.len_val) return null;
        return unsafe { _.ptr[idx] };
    }

    fn ensureChunk(*_, idx: usize): (*Chunk!)? {
        if (idx >= _.len_val) return null;
        if (existing := unsafe { _.ptr[idx] }) {
            return existing;
        }
        const chunk_ptr = unsafe { bun.handleOom(bun.default_allocator.create(Chunk)) };
        unsafe {
            @memset(chunk_ptr, 0);
            _.ptr[idx] = chunk_ptr;
        }
        return chunk_ptr;
    }

    ~init() {
        if (_.cap_val > 0) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                if (c := unsafe { _.ptr[i] }) {
                    unsafe { bun.default_allocator.destroy(c); }
                }
            }
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct PercentilePoint {
    percentile: f64,
    value: u64,
}

/// Owned list of `(percentile, value)` pairs with deterministic RAII cleanup.
pub struct PercentileList {
    ptr: [*]PercentilePoint! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): PercentileList {
        return PercentileList{ ptr: undefined, len_val: 0, cap_val: 0 };
    }

    fn slice(): []const PercentilePoint {
        if (_.len_val == 0) {
            let empty: [0]PercentilePoint = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn push(*_, pt: PercentilePoint) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
            unsafe {
                if (_.cap_val == 0) {
                    const buf = bun.handleOom(bun.default_allocator.alloc(PercentilePoint, new_cap));
                    _.ptr = buf.ptr;
                    _.cap_val = buf.len;
                } else {
                    const old = _.ptr[0.._.cap_val];
                    const buf = bun.handleOom(bun.default_allocator.realloc(old, new_cap));
                    _.ptr = buf.ptr;
                    _.cap_val = buf.len;
                }
            }
        }
        unsafe { _.ptr[_.len_val] = pt; }
        _.len_val += 1;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// The values that one slot stands for.
struct Slot {
    lowest: u64,
    /// A power of two. `lowest + width` is at most `1 << 63`.
    width: u64,

    fn highest(): u64 {
        return _.lowest + (_.width - 1);
    }

    fn median(): u64 {
        return _.lowest + (_.width >> 1);
    }
}

fn pow10U64(exp: u32): u64 {
    let acc: u64 = 1;
    let i: u32 = 0;
    while (i < exp) : (i += 1) {
        acc *= 10;
    }
    return acc;
}

fn nextPowerOfTwoU64(x: u64): u64 {
    const fallback: u64 = @as(u64, 1) << 63;
    return std.math.ceilPowerOfTwo(u64, x) catch fallback;
}

fn ilog2U64(x: u64): u32 {
    return 63 - @as(u32, @clz(x));
}

pub struct Histogram {
    highest_trackable_value: u64,
    unit_magnitude: u32,
    sub_bucket_half_count_magnitude: u32,
    chunks: ChunkTable,
    chunk_count: usize,
    count_val: u64,
    exceeds_val: u64,
    first: usize,
    last: usize,

    /// Counts values up to `highest`, telling apart any two that differ by `lowest` or more
    /// and in their first `figures` decimal digits. Returns `null` if parameters are invalid.
    static fn init(lowest: u64, highest: u64, figures: u32): Histogram? {
        if (lowest < 1 || highest > EMPTY_MIN || lowest > highest / 2 || figures < 1 || figures > 5) {
            return null;
        }
        const sub_bucket_count = nextPowerOfTwoU64(2 * pow10U64(figures));
        const sub_bucket_half_count_magnitude = ilog2U64(sub_bucket_count) - 1;
        const unit_magnitude = ilog2U64(lowest);
        if (unit_magnitude + sub_bucket_half_count_magnitude > 61) {
            return null;
        }
        return Histogram{
            highest_trackable_value: highest,
            unit_magnitude: unit_magnitude,
            sub_bucket_half_count_magnitude: sub_bucket_half_count_magnitude,
            chunks: ChunkTable.init(),
            chunk_count: 0,
            count_val: 0,
            exceeds_val: 0,
            first: std.math.maxInt(usize),
            last: 0,
        };
    }

    /// Whether `value` was counted. One above `highest_trackable_value` adds to `exceeds` instead.
    fn record(*_, value: u64): bool {
        return _.recordN(value, 1);
    }

    fn recordN(*_, value: u64, n: u64): bool {
        if (value <= _.highest_trackable_value) {
            const added = @addWithOverflow(_.count_val, n);
            if (added[1] == 0) {
                const index = _.indexOf(value);
                const ci = index / CHUNK_LEN;
                if (_.chunks.get(ci) == null) {
                    _.addChunk(ci);
                }
                const chunk_opt = _.chunks.get(ci);
                if (chunk_opt != null) {
                    let chunk = chunk_opt.?;
                    const si = index % CHUNK_LEN;
                    unsafe { chunk[si] += n; }
                    _.count_val = added[0];
                    if (index < _.first) _.first = index;
                    if (index > _.last) _.last = index;
                    return true;
                }
            }
        }
        _.exceeds_val = _.exceeds_val +| n;
        return false;
    }

    fn addChunk(*_, index: usize) {
        if (_.chunks.isEmpty()) {
            const last_slot = _.indexOf(_.highest_trackable_value);
            _.chunks = ChunkTable.initNulls(last_slot / CHUNK_LEN + 1);
        }
        const had = _.chunks.get(index) != null;
        if (_.chunks.ensureChunk(index) != null && !had) {
            _.chunk_count += 1;
        }
    }

    /// Counts everything `other` counted, each value as the lowest of its slot in `other`.
    fn add(*_, other: *const Histogram) {
        _.exceeds_val = _.exceeds_val +| other.exceeds_val;
        const added = @addWithOverflow(_.count_val, other.count_val);
        if (added[1] != 0) {
            _.exceeds_val = _.exceeds_val +| other.count_val;
            return;
        }
        if (other.count_val == 0) return;
        const first_ci = other.first / CHUNK_LEN;
        const last_ci = other.last / CHUNK_LEN;
        let ci = first_ci;
        while (ci <= last_ci && ci < other.chunks.len()) : (ci += 1) {
            if (chunk := other.chunks.get(ci)) {
                const base = ci * CHUNK_LEN;
                let si: usize = 0;
                while (si < CHUNK_LEN) : (si += 1) {
                    const n = unsafe { chunk[si] };
                    if (n != 0) {
                        * = _.recordN(other.slot(base + si).lowest, n);
                    }
                }
            }
        }
    }

    /// Moves the counts out, leaving `_` as it was when created.
    fn take(*_): Histogram {
        let moved_chunks = move _.chunks;
        _.chunks = ChunkTable.init();
        let taken = Histogram{
            highest_trackable_value: _.highest_trackable_value,
            unit_magnitude: _.unit_magnitude,
            sub_bucket_half_count_magnitude: _.sub_bucket_half_count_magnitude,
            chunks: move moved_chunks,
            chunk_count: _.chunk_count,
            count_val: _.count_val,
            exceeds_val: _.exceeds_val,
            first: _.first,
            last: _.last,
        };
        _.reset();
        return move taken;
    }

    fn reset(*_) {
        _.chunks.~init();
        _.chunk_count = 0;
        _.count_val = 0;
        _.exceeds_val = 0;
        _.first = std.math.maxInt(usize);
        _.last = 0;
    }

    fn count(): u64 { return _.count_val; }
    fn exceeds(): u64 { return _.exceeds_val; }

    fn min(): u64 {
        if (_.count_val == 0) return EMPTY_MIN;
        return _.slot(_.first).lowest;
    }

    fn max(): u64 {
        if (_.count_val == 0) return 0;
        return _.slot(_.last).highest();
    }

    /// NaN if the histogram is empty.
    fn mean(): f64 {
        if (_.count_val == 0) return std.math.nan(f64);
        let sum: u128 = 0;
        const first_ci = _.first / CHUNK_LEN;
        const last_ci = _.last / CHUNK_LEN;
        let ci = first_ci;
        while (ci <= last_ci && ci < _.chunks.len()) : (ci += 1) {
            if (chunk := _.chunks.get(ci)) {
                const base = ci * CHUNK_LEN;
                let si: usize = 0;
                while (si < CHUNK_LEN) : (si += 1) {
                    const n = unsafe { chunk[si] };
                    if (n != 0) {
                        sum += @as(u128, _.slot(base + si).median()) * @as(u128, n);
                    }
                }
            }
        }
        return @as(f64, @floatFromInt(sum)) / @as(f64, @floatFromInt(_.count_val));
    }

    /// NaN if the histogram is empty.
    fn stddev(): f64 {
        if (_.count_val == 0) return std.math.nan(f64);
        const m = _.mean();
        let sum: f64 = 0.0;
        const first_ci = _.first / CHUNK_LEN;
        const last_ci = _.last / CHUNK_LEN;
        let ci = first_ci;
        while (ci <= last_ci && ci < _.chunks.len()) : (ci += 1) {
            if (chunk := _.chunks.get(ci)) {
                const base = ci * CHUNK_LEN;
                let si: usize = 0;
                while (si < CHUNK_LEN) : (si += 1) {
                    const n = unsafe { chunk[si] };
                    if (n != 0) {
                        const dev = @as(f64, @floatFromInt(_.slot(base + si).median())) - m;
                        sum += dev * dev * @as(f64, @floatFromInt(n));
                    }
                }
            }
        }
        return @sqrt(sum / @as(f64, @floatFromInt(_.count_val)));
    }

    fn valueAtPercentile(percentile: f64): u64 {
        if (_.count_val == 0) return 0;
        const cnt_f = @as(f64, @floatFromInt(_.count_val));
        const rank_f = (percentile / 100.0) * cnt_f + 0.5;
        let rank: u64 = _.count_val;
        if (rank_f < cnt_f) {
            const r_int = @as(u64, @intFromFloat(rank_f));
            rank = if (r_int < 1) 1 else r_int;
        }
        return _.slot(_.indexOfRank(rank)).highest();
    }

    fn indexOfRank(rank: u64): usize {
        const BLOCK: usize = 16;
        let seen: u64 = 0;
        const first_ci = _.first / CHUNK_LEN;
        const last_ci = _.last / CHUNK_LEN;
        let ci = first_ci;
        while (ci <= last_ci && ci < _.chunks.len()) : (ci += 1) {
            if (chunk := _.chunks.get(ci)) {
                let index = ci * CHUNK_LEN;
                let bi: usize = 0;
                while (bi < CHUNK_LEN) : (bi += BLOCK) {
                    let in_block: u64 = 0;
                    let k: usize = 0;
                    while (k < BLOCK) : (k += 1) {
                        in_block += unsafe { chunk[bi + k] };
                    }
                    if (seen + in_block < rank) {
                        seen += in_block;
                        index += BLOCK;
                        continue;
                    }
                    k = 0;
                    while (k < BLOCK) : (k += 1) {
                        seen += unsafe { chunk[bi + k] };
                        if (seen >= rank) return index;
                        index += 1;
                    }
                }
            }
        }
        return _.last;
    }

    fn percentiles(): PercentileList {
        let out = PercentileList.init();
        let target: f64 = 0.0;
        let step: f64 = 50.0;
        let seen: u64 = 0;
        if (_.count_val > 0) {
            const cnt_f = @as(f64, @floatFromInt(_.count_val));
            const first_ci = _.first / CHUNK_LEN;
            const last_ci = _.last / CHUNK_LEN;
            let ci = first_ci;
            while (ci <= last_ci && ci < _.chunks.len()) : (ci += 1) {
                if (chunk := _.chunks.get(ci)) {
                    const base = ci * CHUNK_LEN;
                    let si: usize = 0;
                    while (si < CHUNK_LEN) : (si += 1) {
                        const n = unsafe { chunk[si] };
                        if (n == 0) continue;
                        const sl = _.slot(base + si);
                        seen += n;
                        const reached = 100.0 * @as(f64, @floatFromInt(seen)) / cnt_f;
                        while (target <= reached && target < 100.0) {
                            const val = if (target == 0.0) sl.lowest else sl.highest();
                            out.push(PercentilePoint{ percentile: target, value: val });
                            target += step;
                            step /= 2.0;
                            if (seen == _.count_val) break;
                        }
                    }
                }
            }
        }
        out.push(PercentilePoint{ percentile: 100.0, value: _.max() });
        return move out;
    }

    fn memorySize(): usize {
        return @sizeOf(Histogram) + _.chunks.capacity() * @sizeOf(OptChunkPtr) + _.chunk_count * @sizeOf(Chunk);
    }

    fn indexOf(value: u64): usize {
        const magnitude = _.sub_bucket_half_count_magnitude;
        const bucket_0_bits = _.unit_magnitude + magnitude + 1;
        const lz = @as(u32, @clz(value));
        const used_bits: u32 = 64 - lz;
        const bucket: u32 = if (used_bits > bucket_0_bits) used_bits - bucket_0_bits else 0;
        const shift: u6 = @intCast(bucket + _.unit_magnitude);
        const sub_bucket = value >> shift;
        const mag_shift: u6 = @intCast(magnitude);
        return (@as(usize, bucket) << mag_shift) + @as(usize, @intCast(sub_bucket));
    }

    fn slot(index: usize): Slot {
        const magnitude = _.sub_bucket_half_count_magnitude;
        const mag_shift: u6 = @intCast(magnitude);
        const half_count: usize = @as(usize, 1) << mag_shift;
        const shifted = index >> mag_shift;
        const bucket: usize = if (shifted == 0) 0 else shifted - 1;
        const sub_bucket: usize = if (shifted == 0) index else (index & (half_count - 1)) + half_count;
        const shift: u6 = @intCast(@as(u32, @intCast(bucket)) + _.unit_magnitude);
        return Slot{
            lowest: @as(u64, @intCast(sub_bucket)) << shift,
            width: @as(u64, 1) << shift,
        };
    }

    ~init() {
        _.chunks.~init();
    }
}
