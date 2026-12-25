// Source: bun-v1.5.0 src/runtime/cli/test/ShardsByReach.rs | Eco: standalone

//! `bun test --aot --shard=<index>/<count>`: which test files go together.
//!
//! Every machine deals for itself, so the deal hangs on what all of them have alike and on nothing else:
//! the files, their sizes and the table of recorded times. Whole numbers, and where two are equal the file that comes first.

pub const NO_SHARD: u32 = 0xFFFF_FFFF;
pub const NOBODY: u32 = 0xFFFF_FFFF;
const LIMITS_AT_ONCE: u64 = 15;

pub @c {
    fn Bun__Shards__alloc(bytes: usize, alignment: usize): ([*]u8!)?;
    fn Bun__Shards__realloc(ptr: ([*]u8!)?, old_bytes: usize, new_bytes: usize, alignment: usize): ([*]u8!)?;
    fn Bun__Shards__free(ptr: ([*]u8!)?, bytes: usize, alignment: usize);
}

/// A test file that the run holds back for the memory that it takes: what it costs, and its megabytes.
pub struct HeavyFile {
    cost: u64 = 0,
    megabytes: u32 = 0,
}

/// Owned growable `u32` vector with deterministic RAII cleanup.
pub struct U32Vec {
    ptr: ([*]u32!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn slice(): []const u32 {
        if (_.len == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len] };
        return [];
    }

    fn get(idx: usize): u32 {
        return unsafe { _.ptr.?[idx] };
    }

    fn set(*_, idx: usize, val: u32) {
        unsafe { _.ptr.?[idx] = val; }
    }

    fn ensureCap(*_, needed: usize) {
        if (needed <= _.cap) return;
        let next_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (next_cap < needed) {
            next_cap = next_cap * 2;
        }
        const elem_size = @sizeOf(u32);
        const elem_align = @alignOf(u32);
        const raw = if (_.ptr == null)
            unsafe { Bun__Shards__alloc(next_cap * elem_size, elem_align) }
        else
            unsafe { Bun__Shards__realloc(@ptrCast(_.ptr), _.cap * elem_size, next_cap * elem_size, elem_align) };
        if (raw == null) return;
        _.ptr = unsafe { @ptrCast(@alignCast(raw)) };
        _.cap = next_cap;
    }

    fn push(*_, val: u32) {
        _.ensureCap(_.len + 1);
        if (_.ptr != null) {
            unsafe { _.ptr.?[_.len] = val; }
            _.len += 1;
        }
    }

    fn pop(*_): u32? {
        if (_.len == 0) return null;
        _.len -= 1;
        return unsafe { _.ptr.?[_.len] };
    }

    fn swapRemove(*_, idx: usize): u32 {
        const removed = unsafe { _.ptr.?[idx] };
        _.len -= 1;
        if (idx < _.len) {
            unsafe { _.ptr.?[idx] = _.ptr.?[_.len]; }
        }
        return removed;
    }

    fn clear(*_) {
        _.len = 0;
    }

    static fn filled(count: usize, val: u32): U32Vec {
        let v = U32Vec{};
        if (count > 0) {
            v.ensureCap(count);
            let i: usize = 0;
            while (i < count) : (i += 1) {
                v.push(val);
            }
        }
        return v;
    }

    ~init() {
        if (p := _.ptr) {
            const c = _.cap;
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
            unsafe { Bun__Shards__free(@ptrCast(p), c * @sizeOf(u32), @alignOf(u32)); }
        }
    }
}

/// Owned growable `u64` vector with deterministic RAII cleanup.
pub struct U64Vec {
    ptr: ([*]u64!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn get(idx: usize): u64 {
        return unsafe { _.ptr.?[idx] };
    }

    fn set(*_, idx: usize, val: u64) {
        unsafe { _.ptr.?[idx] = val; }
    }

    fn ensureCap(*_, needed: usize) {
        if (needed <= _.cap) return;
        let next_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (next_cap < needed) {
            next_cap = next_cap * 2;
        }
        const elem_size = @sizeOf(u64);
        const elem_align = @alignOf(u64);
        const raw = if (_.ptr == null)
            unsafe { Bun__Shards__alloc(next_cap * elem_size, elem_align) }
        else
            unsafe { Bun__Shards__realloc(@ptrCast(_.ptr), _.cap * elem_size, next_cap * elem_size, elem_align) };
        if (raw == null) return;
        _.ptr = unsafe { @ptrCast(@alignCast(raw)) };
        _.cap = next_cap;
    }

    fn push(*_, val: u64) {
        _.ensureCap(_.len + 1);
        if (_.ptr != null) {
            unsafe { _.ptr.?[_.len] = val; }
            _.len += 1;
        }
    }

    fn cloneVec(): U64Vec {
        let out = U64Vec{};
        if (_.len > 0) {
            out.ensureCap(_.len);
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                out.push(_.get(i));
            }
        }
        return out;
    }

    static fn filled(count: usize, val: u64): U64Vec {
        let v = U64Vec{};
        if (count > 0) {
            v.ensureCap(count);
            let i: usize = 0;
            while (i < count) : (i += 1) {
                v.push(val);
            }
        }
        return v;
    }

    ~init() {
        if (p := _.ptr) {
            const c = _.cap;
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
            unsafe { Bun__Shards__free(@ptrCast(p), c * @sizeOf(u64), @alignOf(u64)); }
        }
    }
}

/// Owned growable `bool` vector with deterministic RAII cleanup.
struct BoolVec {
    ptr: ([*]bool!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn get(idx: usize): bool {
        return unsafe { _.ptr.?[idx] };
    }

    fn set(*_, idx: usize, val: bool) {
        unsafe { _.ptr.?[idx] = val; }
    }

    fn replace(*_, idx: usize, val: bool): bool {
        const prev = unsafe { _.ptr.?[idx] };
        unsafe { _.ptr.?[idx] = val; }
        return prev;
    }

    static fn filled(count: usize, val: bool): BoolVec {
        let v = BoolVec{};
        if (count > 0) {
            const raw = unsafe { Bun__Shards__alloc(count * @sizeOf(bool), @alignOf(bool)) };
            if (raw != null) {
                v.ptr = unsafe { @ptrCast(@alignCast(raw)) };
                v.len = count;
                v.cap = count;
                let i: usize = 0;
                while (i < count) : (i += 1) {
                    unsafe { v.ptr.?[i] = val; }
                }
            }
        }
        return v;
    }

    ~init() {
        if (p := _.ptr) {
            const c = _.cap;
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
            unsafe { Bun__Shards__free(@ptrCast(p), c * @sizeOf(bool), @alignOf(bool)); }
        }
    }
}

/// Owned growable `HeavyFile` vector with deterministic RAII cleanup.
struct HeavyFileVec {
    ptr: ([*]HeavyFile!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn get(idx: usize): HeavyFile {
        return unsafe { _.ptr.?[idx] };
    }

    fn set(*_, idx: usize, val: HeavyFile) {
        unsafe { _.ptr.?[idx] = val; }
    }

    fn ensureCap(*_, needed: usize) {
        if (needed <= _.cap) return;
        let next_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (next_cap < needed) {
            next_cap = next_cap * 2;
        }
        const elem_size = @sizeOf(HeavyFile);
        const elem_align = @alignOf(HeavyFile);
        const raw = if (_.ptr == null)
            unsafe { Bun__Shards__alloc(next_cap * elem_size, elem_align) }
        else
            unsafe { Bun__Shards__realloc(@ptrCast(_.ptr), _.cap * elem_size, next_cap * elem_size, elem_align) };
        if (raw == null) return;
        _.ptr = unsafe { @ptrCast(@alignCast(raw)) };
        _.cap = next_cap;
    }

    fn push(*_, val: HeavyFile) {
        _.ensureCap(_.len + 1);
        if (_.ptr != null) {
            unsafe { _.ptr.?[_.len] = val; }
            _.len += 1;
        }
    }

    fn swapRemove(*_, idx: usize): HeavyFile {
        const removed = unsafe { _.ptr.?[idx] };
        _.len -= 1;
        if (idx < _.len) {
            unsafe { _.ptr.?[idx] = _.ptr.?[_.len]; }
        }
        return removed;
    }

    ~init() {
        if (p := _.ptr) {
            const c = _.cap;
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
            unsafe { Bun__Shards__free(@ptrCast(p), c * @sizeOf(HeavyFile), @alignOf(HeavyFile)); }
        }
    }
}

/// Owned fixed-length array of `U32Vec` with deterministic RAII cleanup.
struct U32VecTable {
    ptr: ([*]U32Vec!)? = null,
    len: usize = 0,

    static fn create(count: usize): U32VecTable {
        let t = U32VecTable{};
        if (count > 0) {
            const raw = unsafe { Bun__Shards__alloc(count * @sizeOf(U32Vec), @alignOf(U32Vec)) };
            if (raw != null) {
                t.ptr = unsafe { @ptrCast(@alignCast(raw)) };
                t.len = count;
                let i: usize = 0;
                while (i < count) : (i += 1) {
                    unsafe { t.ptr.?[i] = U32Vec{}; }
                }
            }
        }
        return t;
    }

    fn atPtr(idx: usize): *U32Vec! {
        return unsafe { &_.ptr.?[idx] };
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__Shards__free(@ptrCast(p), n * @sizeOf(U32Vec), @alignOf(U32Vec)); }
        }
    }
}

/// Owned fixed-length array of `HeavyFileVec` with deterministic RAII cleanup.
struct HeavyFileVecTable {
    ptr: ([*]HeavyFileVec!)? = null,
    len: usize = 0,

    static fn create(count: usize): HeavyFileVecTable {
        let t = HeavyFileVecTable{};
        if (count > 0) {
            const raw = unsafe { Bun__Shards__alloc(count * @sizeOf(HeavyFileVec), @alignOf(HeavyFileVec)) };
            if (raw != null) {
                t.ptr = unsafe { @ptrCast(@alignCast(raw)) };
                t.len = count;
                let i: usize = 0;
                while (i < count) : (i += 1) {
                    unsafe { t.ptr.?[i] = HeavyFileVec{}; }
                }
            }
        }
        return t;
    }

    fn atPtr(idx: usize): *HeavyFileVec! {
        return unsafe { &_.ptr.?[idx] };
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__Shards__free(@ptrCast(p), n * @sizeOf(HeavyFileVec), @alignOf(HeavyFileVec)); }
        }
    }
}

/// Owned fixed-length array of `Run` with deterministic RAII cleanup.
struct RunVec {
    ptr: ([*]Run!)? = null,
    len: usize = 0,

    static fn filled(count: usize): RunVec {
        let v = RunVec{};
        if (count > 0) {
            const raw = unsafe { Bun__Shards__alloc(count * @sizeOf(Run), @alignOf(Run)) };
            if (raw != null) {
                v.ptr = unsafe { @ptrCast(@alignCast(raw)) };
                v.len = count;
                let i: usize = 0;
                while (i < count) : (i += 1) {
                    unsafe { v.ptr.?[i] = Run{}; }
                }
            }
        }
        return v;
    }

    fn get(idx: usize): Run {
        return unsafe { _.ptr.?[idx] };
    }

    fn set(*_, idx: usize, val: Run) {
        unsafe { _.ptr.?[idx] = val; }
    }

    ~init() {
        if (p := _.ptr) {
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__Shards__free(@ptrCast(p), n * @sizeOf(Run), @alignOf(Run)); }
        }
    }
}

/// Slice view over one file's import list.
pub struct ImportSlice {
    ptr: ([*]const u32!)? = null,
    len: usize = 0,

    fn get(idx: usize): u32 {
        return unsafe { _.ptr.?[idx] };
    }
}

/// What the test files of all shards reach.
pub struct Reach {
    /// The test files are the first of the files, in the order of their paths.
    test_count: usize = 0,
    /// Of each file, the files that it imports.
    imports_ptr: ([*]const ImportSlice!)? = null,
    imports_len: usize = 0,
    /// Of each file, its bytes of source.
    sizes_ptr: ([*]const u64!)? = null,
    sizes_len: usize = 0,
    /// What runs in front of every test file.
    preloads_ptr: ([*]const u32!)? = null,
    preloads_len: usize = 0,

    fn importsAt(idx: usize): ImportSlice {
        return unsafe { _.imports_ptr.?[idx] };
    }

    fn sizeAt(idx: usize): u64 {
        return unsafe { _.sizes_ptr.?[idx] };
    }

    fn preloadAt(idx: usize): u32 {
        return unsafe { _.preloads_ptr.?[idx] };
    }
}

/// What a shard takes, in one unit.
pub struct Costs {
    /// Of each test file, to run it. Not 0.
    of_run_ptr: ([*]const u64!)? = null,
    of_run_len: usize = 0,
    /// To build a thousand bytes of source.
    of_thousand_bytes: u64 = 0,
    /// How many test files run at once.
    at_once: u64 = 0,
    /// Of each test file, the megabytes that it takes where the run holds it back for them, else 0.
    of_heavy_ptr: ([*]const u32!)? = null,
    of_heavy_len: usize = 0,

    fn runAt(idx: usize): u64 {
        return unsafe { _.of_run_ptr.?[idx] };
    }

    fn heavyAt(idx: usize): u32 {
        return unsafe { _.of_heavy_ptr.?[idx] };
    }
}

/// The test files of a shard.
pub struct Run {
    /// What they cost together.
    sum: u64 = 0,
    /// What the one that costs most costs.
    longest: u64 = 0,
    /// `endOfHeavyFiles`.
    heavy_end: u64 = 0,
}

pub struct Deal {
    /// Of each test file.
    shard_of: U32Vec = U32Vec{},
    /// What the shard that takes longest takes.
    longest: u64 = 0,
    /// Of each shard, the bytes of source that it builds.
    bytes_of: U64Vec = U64Vec{},

    fn totalBytes(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.bytes_of.len) : (i += 1) {
            total += _.bytes_of.get(i);
        }
        return total;
    }

    ~init() {}
}

fn heavyGreater(a: HeavyFile, b: HeavyFile): bool {
    if (a.cost != b.cost) return a.cost > b.cost;
    return a.megabytes > b.megabytes;
}

fn heavyLess(a: HeavyFile, b: HeavyFile): bool {
    if (a.cost != b.cost) return a.cost < b.cost;
    return a.megabytes < b.megabytes;
}

/// When the last of the heavy files of a shard ends, if the first begin with the run.
pub fn endOfHeavyFiles(existing: *const HeavyFileVec!, extra: HeavyFile?): u64 {
    let room: u64 = 0;
    let waiting = HeavyFileVec{};
    const existing_len = unsafe { existing.len };
    waiting.ensureCap(existing_len + 1);
    let i: usize = 0;
    while (i < existing_len) : (i += 1) {
        const f = unsafe { existing.get(i) };
        const mb: u64 = f.megabytes;
        if (mb > room) room = mb;
        waiting.push(f);
    }
    if (ex := extra) {
        const mb: u64 = ex.megabytes;
        if (mb > room) room = mb;
        waiting.push(ex);
    }

    // Sort waiting descending by (cost, megabytes).
    i = 1;
    while (i < waiting.len) : (i += 1) {
        const cur = waiting.get(i);
        let j = i;
        while (j > 0 && heavyGreater(cur, waiting.get(j - 1))) {
            waiting.set(j, waiting.get(j - 1));
            j -= 1;
        }
        waiting.set(j, cur);
    }

    let running = HeavyFileVec{};
    let now: u64 = 0;
    let taken: u64 = 0;
    let last: u64 = 0;
    while (true) {
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < waiting.len) : (read_idx += 1) {
            const item = waiting.get(read_idx);
            const mb: u64 = item.megabytes;
            if (taken != 0 && taken + mb > room) {
                waiting.set(write_idx, item);
                write_idx += 1;
            } else {
                taken += mb;
                const end_time = now + item.cost;
                running.push(HeavyFile{ cost: end_time, megabytes: item.megabytes });
                if (end_time > last) last = end_time;
            }
        }
        waiting.len = write_idx;

        if (running.len == 0 || waiting.len == 0) {
            return last;
        }
        let min_at: usize = 0;
        let r: usize = 1;
        while (r < running.len) : (r += 1) {
            if (heavyLess(running.get(r), running.get(min_at))) {
                min_at = r;
            }
        }
        const finished = running.swapRemove(min_at);
        now = finished.cost;
        taken -= finished.megabytes;
    }
}

struct Tails {
    core_bytes: u64 = 0,
    of_test: U32VecTable = U32VecTable{},
    bytes_of_test: U64Vec = U64Vec{},
    tests_of: U32VecTable = U32VecTable{},
    light_below: u64 = 0,

    static fn find(reach: Reach): Tails {
        const count = reach.imports_len;
        const tests = reach.test_count;
        let is_in_core = BoolVec.filled(count, false);
        let to_visit = U32Vec{};

        let p: usize = 0;
        while (p < reach.preloads_len) : (p += 1) {
            const preload = reach.preloadAt(p);
            if (!is_in_core.replace(preload, true)) {
                to_visit.push(preload);
            }
        }
        while (file := to_visit.pop()) {
            const imp = reach.importsAt(file);
            let k: usize = 0;
            while (k < imp.len) : (k += 1) {
                const imported = imp.get(k);
                const at: usize = imported;
                if (at >= tests && !is_in_core.replace(at, true)) {
                    to_visit.push(imported);
                }
            }
        }

        let core_bytes: u64 = 0;
        let f_idx: usize = tests;
        while (f_idx < count) : (f_idx += 1) {
            if (is_in_core.get(f_idx)) {
                core_bytes += reach.sizeAt(f_idx);
            }
        }

        let seen_by = U32Vec.filled(count, NOBODY);
        let of_test = U32VecTable.create(tests);
        let tests_of = U32VecTable.create(count);
        let bytes_of_test = U64Vec.filled(tests, 0);

        let test_idx: usize = 0;
        while (test_idx < tests) : (test_idx += 1) {
            const test_u32 = u32(test_idx);
            seen_by.set(test_idx, test_u32);
            to_visit.push(test_u32);
            const tail_ptr = of_test.atPtr(test_idx);
            let tail_bytes: u64 = 0;
            while (file := to_visit.pop()) {
                const imp = reach.importsAt(file);
                let k: usize = 0;
                while (k < imp.len) : (k += 1) {
                    const imported = imp.get(k);
                    const at: usize = imported;
                    if (is_in_core.get(at) || seen_by.get(at) == test_u32) {
                        continue;
                    }
                    seen_by.set(at, test_u32);
                    to_visit.push(imported);
                    if (at >= tests) {
                        unsafe { tail_ptr.push(imported); }
                        tail_bytes += reach.sizeAt(at);
                        const owners_ptr = tests_of.atPtr(at);
                        unsafe { owners_ptr.push(test_u32); }
                    }
                }
            }
            bytes_of_test.set(test_idx, tail_bytes);
        }

        let beyond_core: u64 = 0;
        f_idx = tests;
        while (f_idx < count) : (f_idx += 1) {
            if (unsafe { tests_of.atPtr(f_idx).len } > 0) {
                beyond_core += reach.sizeAt(f_idx);
            }
        }

        return Tails{
            core_bytes: core_bytes,
            of_test: move of_test,
            bytes_of_test: move bytes_of_test,
            tests_of: move tests_of,
            light_below: (core_bytes + beyond_core) / 2000,
        };
    }

    ~init() {}
}

struct Dealer {
    reach: Reach = Reach{},
    costs: Costs = Costs{},
    tails: Tails = Tails{},
    shard_count: usize = 0,

    fn cost(bytes: u64, run: Run): u64 {
        const alone = if (run.longest > run.heavy_end) run.longest else run.heavy_end;
        const build_cost = (bytes / 1000) *| _.costs.of_thousand_bytes;
        const alone_cost = alone *| _.costs.at_once;
        const run_cost = if (run.sum > alone_cost) run.sum else alone_cost;
        return build_cost +| run_cost;
    }

    fn withRun(run: Run, heavy: *const HeavyFileVec!, test_idx: usize): Run {
        const c = _.costs.runAt(test_idx);
        const mb = _.costs.heavyAt(test_idx);
        const next_longest = if (c > run.longest) c else run.longest;
        const next_heavy = if (mb == 0)
            run.heavy_end
        else
            endOfHeavyFiles(heavy, HeavyFile{ cost: c, megabytes: mb });
        return Run{
            sum: run.sum + c,
            longest: next_longest,
            heavy_end: next_heavy,
        };
    }

    fn weigh(move shard_of: U32Vec): Deal {
        const n_files = _.reach.imports_len;
        let bytes_of = U64Vec.filled(_.shard_count, _.tails.core_bytes);
        let run_of = RunVec.filled(_.shard_count);
        let heavy_of = HeavyFileVecTable.create(_.shard_count);
        let is_empty = BoolVec.filled(_.shard_count, true);
        let has = BoolVec.filled(n_files * _.shard_count, false);

        let test_idx: usize = 0;
        while (test_idx < shard_of.len) : (test_idx += 1) {
            const shard: usize = shard_of.get(test_idx);
            is_empty.set(shard, false);
            const h_ptr = heavy_of.atPtr(shard);
            run_of.set(shard, _.withRun(run_of.get(shard), h_ptr, test_idx));
            const mb = _.costs.heavyAt(test_idx);
            if (mb != 0) {
                unsafe { h_ptr.push(HeavyFile{ cost: _.costs.runAt(test_idx), megabytes: mb }); }
            }
            const tail_ptr = _.tails.of_test.atPtr(test_idx);
            let k: usize = 0;
            const tail_len = unsafe { tail_ptr.len };
            while (k < tail_len) : (k += 1) {
                const file: usize = unsafe { tail_ptr.get(k) };
                const at = shard * n_files + file;
                if (!has.replace(at, true)) {
                    bytes_of.set(shard, bytes_of.get(shard) + _.reach.sizeAt(file));
                }
            }
        }

        let s: usize = 0;
        let longest: u64 = 0;
        while (s < _.shard_count) : (s += 1) {
            if (is_empty.get(s)) {
                bytes_of.set(s, 0);
            }
            const sc = _.cost(bytes_of.get(s), run_of.get(s));
            if (sc > longest) longest = sc;
        }
        return Deal{
            shard_of: move shard_of,
            longest: longest,
            bytes_of: move bytes_of,
        };
    }

    fn dealWithin(limit: u64): U32Vec? {
        const tests = _.reach.test_count;
        const n_files = _.reach.sizes_len;
        const heavy_thresh: u64 = if (_.tails.light_below > 1) _.tails.light_below else 1;
        let shard_of = U32Vec.filled(tests, NO_SHARD);
        let heavy_left = U32Vec{};
        let t: usize = 0;
        while (t < tests) : (t += 1) {
            if (_.tails.bytes_of_test.get(t) >= heavy_thresh) {
                heavy_left.push(u32(t));
            }
        }

        let has_of = BoolVec.filled(_.shard_count * n_files, false);
        let bytes_of = U64Vec.filled(_.shard_count, _.tails.core_bytes);
        let run_of = RunVec.filled(_.shard_count);
        let heavy_of = HeavyFileVecTable.create(_.shard_count);

        let shard: usize = 0;
        while (shard < _.shard_count) : (shard += 1) {
            let adds = if (heavy_left.len == 0) U64Vec{} else _.tails.bytes_of_test.cloneVec();
            let is_first = true;
            let too_long_here = U32Vec{};
            const h_ptr = heavy_of.atPtr(shard);
            while (heavy_left.len > 0) {
                let best_pos: usize = 0;
                let best_test: u32 = heavy_left.get(0);
                let best_score: i64 = 0;
                let idx: usize = 0;
                while (idx < heavy_left.len) : (idx += 1) {
                    const cand = heavy_left.get(idx);
                    const whole = i64(_.tails.bytes_of_test.get(cand));
                    const score: i64 = if (is_first)
                        -whole
                    else
                        10 * i64(adds.get(cand)) - 3 * whole;
                    if (idx == 0 || score < best_score || (score == best_score && cand < best_test)) {
                        best_pos = idx;
                        best_test = cand;
                        best_score = score;
                    }
                }
                const best: usize = best_test;
                const run = _.withRun(run_of.get(shard), h_ptr, best);
                const bytes = bytes_of.get(shard) + adds.get(best);
                if (_.cost(bytes, run) > limit) {
                    let by_sum = run_of.get(shard);
                    by_sum.sum = run.sum;
                    if (_.cost(bytes, by_sum) <= limit) {
                        too_long_here.push(heavy_left.swapRemove(best_pos));
                        continue;
                    }
                    if (is_first) {
                        return null;
                    }
                    break;
                }
                is_first = false;
                * = heavy_left.swapRemove(best_pos);
                shard_of.set(best, u32(shard));
                run_of.set(shard, run);
                const mb = _.costs.heavyAt(best);
                if (mb != 0) {
                    unsafe { h_ptr.push(HeavyFile{ cost: _.costs.runAt(best), megabytes: mb }); }
                }
                const tail_ptr = _.tails.of_test.atPtr(best);
                const tail_len = unsafe { tail_ptr.len };
                let k: usize = 0;
                while (k < tail_len) : (k += 1) {
                    const file_at: usize = unsafe { tail_ptr.get(k) };
                    const has_idx = shard * n_files + file_at;
                    if (has_of.replace(has_idx, true)) {
                        continue;
                    }
                    const fsize = _.reach.sizeAt(file_at);
                    bytes_of.set(shard, bytes_of.get(shard) + fsize);
                    const owners_ptr = _.tails.tests_of.atPtr(file_at);
                    const owners_len = unsafe { owners_ptr.len };
                    let o: usize = 0;
                    while (o < owners_len) : (o += 1) {
                        const owner: usize = unsafe { owners_ptr.get(o) };
                        adds.set(owner, adds.get(owner) - fsize);
                    }
                }
            }
            let r: usize = 0;
            while (r < too_long_here.len) : (r += 1) {
                heavy_left.push(too_long_here.get(r));
            }
        }
        if (heavy_left.len > 0) {
            return null;
        }

        let light = U32Vec{};
        t = 0;
        while (t < tests) : (t += 1) {
            if (shard_of.get(t) == NO_SHARD) {
                light.push(u32(t));
            }
        }
        // Sort light by descending bytes_of_test, descending of_run, ascending test index.
        let i: usize = 1;
        while (i < light.len) : (i += 1) {
            const cur = light.get(i);
            const cur_b = _.tails.bytes_of_test.get(cur);
            const cur_r = _.costs.runAt(cur);
            let j = i;
            while (j > 0) {
                const prev = light.get(j - 1);
                const prev_b = _.tails.bytes_of_test.get(prev);
                const prev_r = _.costs.runAt(prev);
                const cur_before = (cur_b > prev_b) || (cur_b == prev_b && cur_r > prev_r) || (cur_b == prev_b && cur_r == prev_r && cur < prev);
                if (!cur_before) break;
                light.set(j, prev);
                j -= 1;
            }
            light.set(j, cur);
        }

        i = 0;
        while (i < light.len) : (i += 1) {
            const test_idx: usize = light.get(i);
            const tail_ptr = _.tails.of_test.atPtr(test_idx);
            const tail_len = unsafe { tail_ptr.len };

            let found_shard = false;
            let best_shard: usize = 0;
            let best_added: u64 = 0;
            let best_cost: u64 = 0;
            let best_run = Run{};

            let s: usize = 0;
            while (s < _.shard_count) : (s += 1) {
                let added: u64 = 0;
                let k: usize = 0;
                while (k < tail_len) : (k += 1) {
                    const file_at: usize = unsafe { tail_ptr.get(k) };
                    if (!has_of.get(s * n_files + file_at)) {
                        added += _.reach.sizeAt(file_at);
                    }
                }
                const run = _.withRun(run_of.get(s), heavy_of.atPtr(s), test_idx);
                const c = _.cost(bytes_of.get(s) + added, run);
                if (c <= limit) {
                    if (!found_shard || added < best_added || (added == best_added && c < best_cost)) {
                        found_shard = true;
                        best_shard = s;
                        best_added = added;
                        best_cost = c;
                        best_run = run;
                    }
                }
            }
            if (!found_shard) {
                return null;
            }
            shard_of.set(test_idx, u32(best_shard));
            bytes_of.set(best_shard, bytes_of.get(best_shard) + best_added);
            run_of.set(best_shard, best_run);
            const mb = _.costs.heavyAt(test_idx);
            if (mb != 0) {
                unsafe { heavy_of.atPtr(best_shard).push(HeavyFile{ cost: _.costs.runAt(test_idx), megabytes: mb }); }
            }
            let k: usize = 0;
            while (k < tail_len) : (k += 1) {
                const file_at: usize = unsafe { tail_ptr.get(k) };
                has_of.set(best_shard * n_files + file_at, true);
            }
        }
        return shard_of;
    }

    ~init() {}
}

fn isBetterDeal(candidate: *const Deal!, current: *const Deal!): bool {
    const cl = unsafe { candidate.longest };
    const bl = unsafe { current.longest };
    if (cl != bl) return cl < bl;
    return unsafe { candidate.totalBytes() < current.totalBytes() };
}

/// `otherwise`: the shard of each test file as `--shard` deals without `--aot`.
pub fn deal(
    reach: Reach,
    costs: Costs,
    shard_count: usize,
    move otherwise: U32Vec,
): Deal {
    const dealer = Dealer{
        reach: reach,
        costs: costs,
        tails: Tails.find(reach),
        shard_count: shard_count,
    };
    let best = dealer.weigh(move otherwise);

    let run_sum: u64 = 0;
    let run_max: u64 = 0;
    let i: usize = 0;
    while (i < costs.of_run_len) : (i += 1) {
        const r = costs.runAt(i);
        run_sum += r;
        if (r > run_max) run_max = r;
    }
    const least = Run{
        sum: if (shard_count > 0) run_sum / u64(shard_count) else 0,
        longest: run_max,
        heavy_end: 0,
    };
    const shortest = dealer.cost(dealer.tails.core_bytes, least);
    let too_short: u64 = shortest -| 1;
    let reached: u64 = best.longest;

    let tries_what_is_reached = true;
    while (tries_what_is_reached || (reached -| too_short) > 1 + reached / 256) {
        const span = reached -| too_short;
        let step = span / (LIMITS_AT_ONCE + 1);
        if (step < 1) step = 1;

        let limits: [16]u64 = undefined;
        let limits_len: usize = 0;
        let nth: u64 = 1;
        while (nth <= LIMITS_AT_ONCE) : (nth += 1) {
            const lim = too_short + nth * step;
            if (lim >= reached) break;
            limits[limits_len] = lim;
            limits_len += 1;
        }
        if (tries_what_is_reached) {
            tries_what_is_reached = false;
            limits[limits_len] = reached;
            limits_len += 1;
        }

        let found_at: usize = limits_len;
        let found_shards = U32Vec{};
        let at: usize = 0;
        while (at < limits_len) : (at += 1) {
            if (shards := dealer.dealWithin(limits[at])) {
                found_at = at;
                found_shards = move shards;
                break;
            }
        }

        if (found_at == limits_len) {
            too_short = if (limits_len > 0) limits[limits_len - 1] else reached;
            continue;
        }
        if (found_at > 0) {
            too_short = limits[found_at - 1];
        }
        let candidate = dealer.weigh(move found_shards);
        if (isBetterDeal(&candidate, &best)) {
            best = move candidate;
        }
        reached = if (limits[found_at] < best.longest) limits[found_at] else best.longest;
    }
    return best;
}
