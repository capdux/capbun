// Source: bun-v1.5.0 src/lint/driver/walk.rs | Eco: standalone
//! Visits a tree of directories on all threads. A thread goes on with a deeper directory while others are busy with
//! higher ones, and only waits for them before a step whose order shows. A thread that has no directory to visit
//! starts on the files.

pub struct FatalError { code: i32, message: []const u8 }
pub struct FailureRecord { depth: usize, fatal: FatalError }

pub struct Pool {
    max_threads: usize,
    expected_bytes: u64,

    fn threads(): usize { return _.max_threads; }
    fn threadsFor(total_size: u64): usize {
        if (_.max_threads <= 1) return 1;
        const needed: usize = @intCast(@max(@as(u64, 1), total_size / (64 * 1024)));
        return @min(_.max_threads, needed);
    }
    fn expectFiles(*_, total_size: u64) {
        if (total_size > _.expected_bytes) _.expected_bytes = total_size;
    }
}

/// Minimal RAII dynamic list isolating allocator operations inside `unsafe`.
pub struct DynList<T> {
    ptr: ([*]T)?,
    len_val: usize,
    cap_val: usize,

    static fn empty(): DynList<T> { return DynList<T>{ ptr: null, len_val: 0, cap_val: 0 }; }

    ~init() {
        if (p := _.ptr) { if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }

    fn items(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }

    fn itemsMut(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return unsafe { const p: [*]T! = @ptrFromInt(@alignOf(T)); p[0..0] };
    }

    fn push(*_, val: T) {
        if (_.len_val == _.cap_val) {
            const next_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            let mem = unsafe { std.heap.c_allocator.alloc(T, next_cap) catch @panic("OOM") };
            if (p := _.ptr) {
                if (_.len_val > 0) @memcpy(mem[0.._.len_val], unsafe { p[0.._.len_val] });
                if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            }
            _.ptr = mem.ptr;
            _.cap_val = next_cap;
        }
        if (p := _.ptr) { let dst = p; unsafe { dst[_.len_val] = val; } _.len_val += 1; }
    }

    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        if (p := _.ptr) return unsafe { p[_.len_val] };
        return null;
    }
}

pub struct Level<T> {
    waiting: DynList<T>,
    /// Those that wait and those that are being visited.
    unfinished: usize,
    ~init() { _.waiting.~init(); }
}

pub struct DepthItem<T> { depth: usize, item: T }
pub struct SizedFile<F> { file: F, size: u64 }

pub struct FoundEntries<T, F> {
    directories: DynList<T>,
    files: DynList<SizedFile<F> >,
    ~init() { _.directories.~init(); _.files.~init(); }
}

fn bitIndex(size: u64): u6 {
    const v: u64 = if (size > 0) size else 1;
    return @intCast(63 - @clz(v));
}

pub struct FileBucket<F> {
    chunks: DynList<DynList<F> >,
    static fn empty(): FileBucket<F> { return FileBucket<F>{ chunks: DynList<DynList<F> >.empty() }; }
    ~init() {
        for (*c of _.chunks.itemsMut()) { c.~init(); }
        _.chunks.~init();
    }
}

pub struct WalkState<T, F> {
    /// By depth.
    levels: DynList<Level<T> >,
    /// No level above it has a directory that waits.
    first_waiting: usize,
    /// All levels above it are finished.
    first_unfinished: usize,
    waiting: usize,
    /// The highest, with its depth. Nothing below it is visited.
    failure: FailureRecord?,
    /// By the number of bits in their size, in short lists, none empty.
    files: [64]FileBucket<F>,
    /// One bit for each of `files` that isn't empty.
    sizes: u64,
    total_size: u64,
    /// The number of threads that have started on files.
    workers: usize,

    static fn init(): WalkState<T, F> {
        let buckets: [64]FileBucket<F> = undefined;
        let i: usize = 0;
        while (i < 64) : (i += 1) { buckets[i] = FileBucket<F>.empty(); }
        return WalkState<T, F>{
            levels: DynList<Level<T> >.empty(), first_waiting: 0, first_unfinished: 0,
            waiting: 0, failure: null, files: buckets, sizes: 0, total_size: 0, workers: 0,
        };
    }

    ~init() {
        for (*lvl of _.levels.itemsMut()) { lvl.~init(); }
        _.levels.~init();
        let i: usize = 0;
        while (i < 64) : (i += 1) { _.files[i].~init(); }
    }

    fn addFile(*_, file: F, size: u64) {
        const bit = bitIndex(size);
        const idx: usize = @as(usize, bit);
        const chunks = _.files[idx].chunks.itemsMut();
        if (chunks.len > 0 && chunks[chunks.len - 1].len_val < 256) {
            chunks[chunks.len - 1].push(file);
        } else {
            let chunk = DynList<F>.empty();
            chunk.push(file);
            _.files[idx].chunks.push(move chunk);
        }
        _.sizes |= (@as(u64, 1) << bit);
        _.total_size += size;
    }

    /// One of the largest, so no thread starts a big file when the others are nearly done.
    fn takeFile(*_): F? {
        if (_.sizes == 0) return null;
        const bit: u6 = @intCast(63 - @clz(_.sizes));
        const idx: usize = @as(usize, bit);
        const chunks = _.files[idx].chunks.itemsMut();
        if (chunks.len == 0) return null;
        const last_idx = chunks.len - 1;
        const popped = chunks[last_idx].pop();
        if (chunks[last_idx].len_val == 0) {
            if (empty_chunk := _.files[idx].chunks.pop()) {
                let drop_c = empty_chunk;
                drop_c.~init();
            }
        }
        if (_.files[idx].chunks.len_val == 0) _.sizes &= ~(@as(u64, 1) << bit);
        return popped;
    }

    fn add(*_, depth: usize, found: []const T) {
        if (found.len == 0 || _.hasFailedAbove(depth)) return;
        while (depth >= _.levels.len_val) {
            _.levels.push(Level<T>{ waiting: DynList<T>.empty(), unfinished: 0 });
        }
        _.waiting += found.len;
        if (depth < _.first_waiting) _.first_waiting = depth;
        const lvls = _.levels.itemsMut();
        lvls[depth].unfinished += found.len;
        for (item of found) { lvls[depth].waiting.push(item); }
    }

    /// One of the highest that wait.
    fn take(*_): DepthItem<T>? {
        const lvls = _.levels.itemsMut();
        while (_.first_waiting < lvls.len) {
            if (next_dir := lvls[_.first_waiting].waiting.pop()) {
                _.waiting -= 1;
                return DepthItem<T>{ depth: _.first_waiting, item: next_dir };
            }
            _.first_waiting += 1;
        }
        return null;
    }

    /// Returns whether that was the last of the highest unfinished level.
    fn finish(*_, depth: usize): bool {
        const lvls = _.levels.itemsMut();
        lvls[depth].unfinished -= 1;
        const before = _.first_unfinished;
        while (_.first_unfinished < lvls.len && lvls[_.first_unfinished].unfinished == 0) {
            _.first_unfinished += 1;
        }
        return _.first_unfinished > before;
    }

    fn hasFailedAbove(depth: usize): bool {
        if (f := _.failure) return f.depth < depth;
        return false;
    }

    fn isOver(): bool { return _.first_unfinished == _.levels.len_val; }
}

pub struct Walk<T, F> {
    mutex: std.Thread.Mutex,
    has_waiting: std.Thread.Condition,
    has_finished_level: std.Thread.Condition,
    state: WalkState<T, F>,

    static fn init(): Walk<T, F> {
        return Walk<T, F>{ mutex: .{}, has_waiting: .{}, has_finished_level: .{}, state: WalkState<T, F>.init() };
    }

    ~init() { _.state.~init(); }

    fn awaitTurn(*_, depth: usize): bool {
        _.mutex.lock();
        defer _.mutex.unlock();
        while (_.state.first_unfinished < depth) { _.has_finished_level.wait(&_.mutex); }
        return !_.state.hasFailedAbove(depth);
    }

    /// Runs until nothing is left, or more than `most` directories wait.
    fn work(
        *_,
        pool: *Pool,
        visit_ctx: *!,
        visit_fn: *const fn (*!, T, *const fn (*!, usize) bool, *!) FoundEntries<T, F>?,
        worker_ctx: *!?,
        worker_fn: (*const fn (*!, F, bool) void)?,
        most: usize,
    ) {
        let started_worker = false;
        _.mutex.lock();
        defer _.mutex.unlock();
        while (_.state.waiting <= most) {
            if (taken := _.state.take()) {
                if (!_.state.hasFailedAbove(taken.depth)) {
                    _.mutex.unlock();
                    const visit_opt = visit_fn(visit_ctx, taken.item, awaitTurnShim, unsafe { @ptrCast(_) });
                    _.mutex.lock();
                    if (found_val := visit_opt) {
                        let found = found_val;
                        const count = found.directories.len_val + found.files.len_val;
                        const has_files = found.files.len_val > 0;
                        _.state.add(taken.depth + 1, found.directories.items());
                        for (sf of found.files.items()) { _.state.addFile(sf.file, sf.size); }
                        const t_for = pool.threadsFor(_.state.total_size);
                        const only_some = _.state.workers >= t_for && _.state.workers < pool.threads();
                        if ((has_files && only_some) || count > 1) { _.has_waiting.broadcast(); }
                        pool.expectFiles(_.state.total_size);
                    } else if (!_.state.hasFailedAbove(taken.depth + 1)) {
                        _.state.failure = FailureRecord{ depth: taken.depth, fatal: FatalError{ code: -1, message: "visit failed" } };
                    }
                }
                if (_.state.finish(taken.depth)) {
                    _.has_finished_level.broadcast();
                    if (_.state.isOver()) _.has_waiting.broadcast();
                }
            } else {
                if (wfn := worker_fn) {
                    if (wctx := worker_ctx) {
                        const can_take = _.state.failure == null && (started_worker || _.state.workers < pool.threadsFor(_.state.total_size));
                        if (can_take) {
                            if (file := _.state.takeFile()) {
                                if (!started_worker) { _.state.workers += 1; started_worker = true; }
                                const is_over = _.state.isOver();
                                _.mutex.unlock();
                                wfn(wctx, file, is_over);
                                _.mutex.lock();
                                continue;
                            }
                        }
                    }
                }
                if (_.state.isOver()) break;
                _.has_waiting.wait(&_.mutex);
            }
        }
    }

    static fn awaitTurnShim(raw: *!, depth: usize): bool {
        const self_ptr: *@This()! = unsafe { @ptrCast(@alignCast(raw)) };
        return unsafe { self_ptr.awaitTurn(depth) };
    }
}

/// Few directories are listed in the time it takes to start threads.
pub const FEW_DIRS: usize = 8;
