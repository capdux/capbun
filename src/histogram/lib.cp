// Source: bun-v1.5.0 src/histogram/lib.rs | Eco: standalone
//! A histogram of integers that keeps a fixed number of significant decimal digits over its whole range.
//! It backs `createHistogram()` and `monitorEventLoopDelay()` of `node:perf_hooks`.

const EMPTY_MIN: u64 = @as(u64, std.math.maxInt(i64));
const CHUNK_LEN: usize = 512;
type Chunk = [CHUNK_LEN]u64;
type OptChunkPtr = (*Chunk!)?;

pub struct PercentileEntry {
    percentile: f64,
    value: u64,
}

pub struct PercentileList {
    ptr: ([*]PercentileEntry!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): PercentileList { return PercentileList{ ptr: null, len_val: 0, cap_val: 0 }; }

    fn asSlice(): []const PercentileEntry {
        if (_.len_val == 0) {
            let empty_arr: [0]PercentileEntry = undefined;
            return empty_arr[0..0];
        }
        return unsafe { _.ptr.?[0.._.len_val] };
    }

    fn push(*_, entry: PercentileEntry) {
        if (_.len_val >= _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 64 else _.cap_val * 2;
            unsafe {
                const alloc = std.heap.c_allocator;
                const buf = if (_.cap_val == 0) alloc.alloc(PercentileEntry, new_cap) catch @panic("OOM") else alloc.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = buf.ptr;
                _.cap_val = buf.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = entry; }
        _.len_val += 1;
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

struct ChunkTable {
    ptr: ([*]OptChunkPtr!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): ChunkTable { return ChunkTable{ ptr: null, len_val: 0, cap_val: 0 }; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn capacity(): usize { return _.cap_val; }

    fn allocNulls(*_, count: usize) {
        if (count == 0) return;
        unsafe {
            const buf = std.heap.c_allocator.alloc(OptChunkPtr, count) catch @panic("OOM");
            @memset(buf, null);
            _.ptr = buf.ptr;
            _.len_val = buf.len;
            _.cap_val = buf.len;
        }
    }

    fn get(idx: usize): (*Chunk!)? {
        if (idx >= _.len_val) return null;
        return unsafe { _.ptr.?[idx] };
    }

    fn ensureChunk(*_, idx: usize): bool {
        if (idx >= _.len_val || unsafe { _.ptr.?[idx] } != null) return false;
        const chunk_ptr = unsafe { std.heap.c_allocator.create(Chunk) catch @panic("OOM") };
        unsafe {
            @memset(chunk_ptr, 0);
            _.ptr.?[idx] = chunk_ptr;
        }
        return true;
    }

    fn take(*_): ChunkTable {
        const out = ChunkTable{ ptr: _.ptr, len_val: _.len_val, cap_val: _.cap_val };
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
        return move out;
    }

    fn clear(*_) {
        if (_.cap_val > 0) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                if (c := unsafe { _.ptr.?[i] }) { unsafe { std.heap.c_allocator.destroy(c); } }
            }
            unsafe { std.heap.c_allocator.free(_.ptr.?[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }

    ~init() { _.clear(); }
}

struct Slot {
    lowest: u64,
    width: u64,

    fn highest(): u64 { return _.lowest + (_.width - 1); }
    fn median(): u64 { return _.lowest + (_.width >> 1); }
}

fn pow10U64(figures: u32): u64 {
    let result: u64 = 1;
    let i: u32 = 0;
    while (i < figures) : (i += 1) { result *= 10; }
    return result;
}

fn nextPowerOfTwoU64(n: u64): u64 {
    if (n <= 1) return 1;
    const shift: u6 = @as(u6, @truncate(@as(u32, 64) - @as(u32, @clz(n - 1))));
    return @as(u64, 1) << shift;
}

fn ilog2U64(n: u64): u32 { return @as(u32, 63) - @as(u32, @clz(n)); }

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

    static fn init(lowest: u64, highest: u64, figures: u32): Histogram? {
        if (lowest < 1 || highest > EMPTY_MIN || lowest > highest / 2 || figures < 1 || figures > 5) return null;
        const sub_bucket_count = nextPowerOfTwoU64(2 * pow10U64(figures));
        const sub_bucket_half_count_magnitude = ilog2U64(sub_bucket_count) - 1;
        const unit_magnitude = ilog2U64(lowest);
        if (unit_magnitude + sub_bucket_half_count_magnitude > 61) return null;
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

    fn record(*_, value: u64): bool { return _.recordN(value, 1); }

    fn recordN(*_, value: u64, n: u64): bool {
        if (value <= _.highest_trackable_value) {
            const added = @addWithOverflow(_.count_val, n);
            if (added[1] == 0) {
                const idx = _.indexOf(value);
                const chunk_idx = idx / CHUNK_LEN;
                if (_.chunks.get(chunk_idx) == null) _.addChunk(chunk_idx);
                if (chunk_ptr := _.chunks.get(chunk_idx)) {
                    unsafe { chunk_ptr.*[idx % CHUNK_LEN] += n; }
                    _.count_val = added[0];
                    if (idx < _.first) _.first = idx;
                    if (idx > _.last) _.last = idx;
                    return true;
                }
            }
        }
        _.exceeds_val +|= n;
        return false;
    }

    fn addChunk(*_, idx: usize) {
        if (_.chunks.isEmpty()) {
            _.chunks.allocNulls(_.indexOf(_.highest_trackable_value) / CHUNK_LEN + 1);
        }
        if (_.chunks.ensureChunk(idx)) _.chunk_count += 1;
    }

    fn add(*_, other: *const Histogram) {
        _.exceeds_val +|= other.exceeds_val;
        const sum = @addWithOverflow(_.count_val, other.count_val);
        if (sum[1] != 0) {
            _.exceeds_val +|= other.count_val;
            return;
        }
        if (other.count_val == 0) return;
        let ci: usize = other.first / CHUNK_LEN;
        const last_chunk = other.last / CHUNK_LEN;
        while (ci <= last_chunk) : (ci += 1) {
            if (chunk_ptr := other.chunks.get(ci)) {
                const base = ci * CHUNK_LEN;
                let s: usize = 0;
                while (s < CHUNK_LEN) : (s += 1) {
                    const n = unsafe { chunk_ptr.*[s] };
                    if (n != 0) { * = _.recordN(other.slot(base + s).lowest, n); }
                }
            }
        }
    }

    fn take(*_): Histogram {
        const taken = Histogram{
            highest_trackable_value: _.highest_trackable_value,
            unit_magnitude: _.unit_magnitude,
            sub_bucket_half_count_magnitude: _.sub_bucket_half_count_magnitude,
            chunks: _.chunks.take(),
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
        _.chunks.clear();
        _.chunk_count = 0;
        _.count_val = 0;
        _.exceeds_val = 0;
        _.first = std.math.maxInt(usize);
        _.last = 0;
    }

    fn count(): u64 { return _.count_val; }
    fn exceeds(): u64 { return _.exceeds_val; }
    fn min(): u64 { return if (_.count_val == 0) EMPTY_MIN else _.slot(_.first).lowest; }
    fn max(): u64 { return if (_.count_val == 0) 0 else _.slot(_.last).highest(); }

    fn mean(): f64 {
        if (_.count_val == 0) return std.math.nan(f64);
        let total: u128 = 0;
        let ci: usize = _.first / CHUNK_LEN;
        const last_chunk = _.last / CHUNK_LEN;
        while (ci <= last_chunk) : (ci += 1) {
            if (chunk_ptr := _.chunks.get(ci)) {
                const base = ci * CHUNK_LEN;
                let s: usize = 0;
                while (s < CHUNK_LEN) : (s += 1) {
                    const n = unsafe { chunk_ptr.*[s] };
                    if (n != 0) total += @as(u128, _.slot(base + s).median()) * @as(u128, n);
                }
            }
        }
        return @as(f64, @floatFromInt(total)) / @as(f64, @floatFromInt(_.count_val));
    }

    fn stddev(): f64 {
        if (_.count_val == 0) return std.math.nan(f64);
        const avg = _.mean();
        let sum_sq: f64 = 0.0;
        let ci: usize = _.first / CHUNK_LEN;
        const last_chunk = _.last / CHUNK_LEN;
        while (ci <= last_chunk) : (ci += 1) {
            if (chunk_ptr := _.chunks.get(ci)) {
                const base = ci * CHUNK_LEN;
                let s: usize = 0;
                while (s < CHUNK_LEN) : (s += 1) {
                    const n = unsafe { chunk_ptr.*[s] };
                    if (n != 0) {
                        const dev = @as(f64, @floatFromInt(_.slot(base + s).median())) - avg;
                        sum_sq += dev * dev * @as(f64, @floatFromInt(n));
                    }
                }
            }
        }
        return @sqrt(sum_sq / @as(f64, @floatFromInt(_.count_val)));
    }

    fn valueAtPercentile(percentile: f64): u64 {
        if (_.count_val == 0) return 0;
        const cnt_f = @as(f64, @floatFromInt(_.count_val));
        const raw_rank = (percentile / 100.0) * cnt_f + 0.5;
        let rank: u64 = _.count_val;
        if (raw_rank < cnt_f) {
            const floored = @as(u64, @intFromFloat(raw_rank));
            rank = if (floored < 1) 1 else floored;
        }
        return _.slot(_.indexOfRank(rank)).highest();
    }

    fn indexOfRank(rank: u64): usize {
        const BLOCK: usize = 16;
        let seen: u64 = 0;
        let ci: usize = _.first / CHUNK_LEN;
        const last_chunk = _.last / CHUNK_LEN;
        while (ci <= last_chunk) : (ci += 1) {
            if (chunk_ptr := _.chunks.get(ci)) {
                let idx = ci * CHUNK_LEN;
                let b: usize = 0;
                while (b < CHUNK_LEN) : (b += BLOCK) {
                    let in_block: u64 = 0;
                    let k: usize = 0;
                    while (k < BLOCK) : (k += 1) { in_block += unsafe { chunk_ptr.*[b + k] }; }
                    if (seen + in_block < rank) {
                        seen += in_block;
                        idx += BLOCK;
                        continue;
                    }
                    k = 0;
                    while (k < BLOCK) : (k += 1) {
                        seen += unsafe { chunk_ptr.*[b + k] };
                        if (seen >= rank) return idx;
                        idx += 1;
                    }
                }
            }
        }
        return _.last;
    }

    fn percentiles(): PercentileList {
        let out = PercentileList.init();
        let target: f64 = 0.0;
        let step_val: f64 = 50.0;
        let seen: u64 = 0;
        if (_.count_val > 0) {
            let ci: usize = _.first / CHUNK_LEN;
            const last_chunk = _.last / CHUNK_LEN;
            while (ci <= last_chunk) : (ci += 1) {
                if (chunk_ptr := _.chunks.get(ci)) {
                    const base = ci * CHUNK_LEN;
                    let s: usize = 0;
                    while (s < CHUNK_LEN) : (s += 1) {
                        const n = unsafe { chunk_ptr.*[s] };
                        if (n == 0) continue;
                        const sl = _.slot(base + s);
                        seen += n;
                        const reached = 100.0 * @as(f64, @floatFromInt(seen)) / @as(f64, @floatFromInt(_.count_val));
                        while (target <= reached && target < 100.0) {
                            const val = if (target == 0.0) sl.lowest else sl.highest();
                            out.push(PercentileEntry{ percentile: target, value: val });
                            target += step_val;
                            step_val /= 2.0;
                            if (seen == _.count_val) break;
                        }
                    }
                }
            }
        }
        out.push(PercentileEntry{ percentile: 100.0, value: _.max() });
        return move out;
    }

    fn memorySize(): usize {
        return @sizeOf(Histogram) + _.chunks.capacity() * @sizeOf(OptChunkPtr) + _.chunk_count * @sizeOf(Chunk);
    }

    fn indexOf(value: u64): usize {
        const mag = _.sub_bucket_half_count_magnitude;
        const bucket_0_bits = _.unit_magnitude + mag + 1;
        const bits_used: u32 = @as(u32, 64) - @as(u32, @clz(value));
        const bucket: u32 = if (bits_used > bucket_0_bits) bits_used - bucket_0_bits else 0;
        const shift: u6 = @as(u6, @truncate(bucket + _.unit_magnitude));
        const sub_bucket = value >> shift;
        const mag_shift: u6 = @as(u6, @truncate(mag));
        return (@as(usize, bucket) << mag_shift) + @as(usize, @truncate(sub_bucket));
    }

    fn slot(idx: usize): Slot {
        const mag = _.sub_bucket_half_count_magnitude;
        const mag_shift: u6 = @as(u6, @truncate(mag));
        const half_count: usize = @as(usize, 1) << mag_shift;
        const shifted = idx >> mag_shift;
        let bucket: usize = 0;
        let sub_bucket: usize = idx;
        if (shifted != 0) {
            bucket = shifted - 1;
            sub_bucket = (idx & (half_count - 1)) + half_count;
        }
        const shift: u6 = @as(u6, @truncate(@as(u32, @truncate(bucket)) + _.unit_magnitude));
        return Slot{ lowest: @as(u64, sub_bucket) << shift, width: @as(u64, 1) << shift };
    }

    ~init() { _.chunks.clear(); }
}
