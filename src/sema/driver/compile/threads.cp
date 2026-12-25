// Source: bun-v1.5.0 src/sema/driver/compile/threads.rs | Eco: standalone
//! Thread pool region helpers, fitted thread accounting, and C-ABI region callbacks.

pub const WORKER_STACK_SIZE: usize = 4 * 1024 * 1024;
pub const FOR_ANY_CHECK: usize = 2;
pub const SOURCE_BYTES_PER_THREAD: usize = 256 * 1024;

pub const TaskCallback = *const fn (*TaskNode!);
pub const WorkFn = *const fn (*!, usize);
pub const VoidFn = *const fn (*!);
pub const ExternRunFn = *const fn (*!) callconv(.c);

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,

    fn slice(): []const T { return if (_.len == 0) [] else unsafe { _.ptr.?[0.._.len] }; }

    fn reserve(*_, extra: usize) {
        const need = _.len + extra;
        if (need <= _.cap) return;
        let nc = if (_.cap == 0) 8 else _.cap;
        while (nc < need) nc *= 2;
        unsafe {
            const mem = if (_.cap == 0) std.heap.c_allocator.alloc(T, nc) catch @panic("OOM")
                else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap = mem.len;
        }
    }

    fn push(*_, item: T) {
        if (_.len == _.cap) _.reserve(1);
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }

    fn pop(*_): T? {
        if (_.len == 0) return null;
        _.len -= 1;
        return unsafe { _.ptr.?[_.len] };
    }

    fn clear(*_) { _.len = 0; }

    ~init() {
        if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

pub struct TaskNode {
    next: (*TaskNode!)? = null,
    callback: TaskCallback? = null,
}

pub struct TaskBatch {
    head: (*TaskNode!)? = null,
    tail: (*TaskNode!)? = null,
    len: usize = 0,

    static fn empty(): TaskBatch { return TaskBatch{}; }
    static fn fromNode(node: *TaskNode!): TaskBatch { return TaskBatch{ head: node, tail: node, len: 1 }; }

    fn push(*_, node: *TaskNode!) {
        unsafe {
            node.next = null;
            if (tail := _.tail) {
                tail.next = node;
                _.tail = node;
            } else {
                _.head = node;
                _.tail = node;
            }
        }
        _.len += 1;
    }

    fn pop(*_): (*TaskNode!)? {
        if (head := _.head) {
            unsafe {
                _.head = head.next;
                if (_.head == null) _.tail = null;
                head.next = null;
            }
            if (_.len > 0) _.len -= 1;
            return head;
        }
        return null;
    }

    fn isEmpty(): bool { return _.len == 0; }
}

pub struct ThreadCacheEntry {
    worker_id: u32 = 0,
    scratch_bytes: usize = 0,
    generation: u64 = 0,
}

pub struct ThreadCaches {
    idle: VecBuf<ThreadCacheEntry> = VecBuf<ThreadCacheEntry>{},
    mutex: std.Thread.Mutex = .{},

    static fn init(): ThreadCaches { return ThreadCaches{}; }
    ~init() { _.idle.~init(); }

    fn pushIdle(*_, entry: ThreadCacheEntry) {
        _.mutex.lock();
        defer _.mutex.unlock();
        _.idle.push(entry);
    }

    fn popIdle(*_): ThreadCacheEntry? {
        _.mutex.lock();
        defer _.mutex.unlock();
        return _.idle.pop();
    }

    fn clearIdle(*_) {
        _.mutex.lock();
        defer _.mutex.unlock();
        _.idle.clear();
    }

    fn idleCount(*_): usize {
        _.mutex.lock();
        defer _.mutex.unlock();
        return _.idle.len;
    }
}

pub fn dropThreadCaches(caches: *ThreadCaches) {
    caches.clearIdle();
}

pub struct PoolConfig {
    max_threads: u32 = 8,
    stack_size: usize = WORKER_STACK_SIZE,
    spare_threads: bool = false,
}

pub struct RegionPool {
    name: string = "Bun Compile",
    max_threads_limit: usize = 8,
    allowed_count: std.atomic.Value(usize) = std.atomic.Value(usize).init(8),
    started_count: std.atomic.Value(usize) = std.atomic.Value(usize).init(0),
    active_count: std.atomic.Value(usize) = std.atomic.Value(usize).init(0),
    idle_wakes: std.atomic.Value(usize) = std.atomic.Value(usize).init(0),
    has_spare_threads: bool = false,
    queue_mutex: std.Thread.Mutex = .{},
    queued: TaskBatch = TaskBatch.empty(),

    static fn init(config: PoolConfig): RegionPool {
        const cap: usize = if (config.max_threads == 0) 1 else @as(usize, config.max_threads);
        return RegionPool{
            max_threads_limit: cap,
            allowed_count: std.atomic.Value(usize).init(cap),
            started_count: std.atomic.Value(usize).init(0),
            active_count: std.atomic.Value(usize).init(0),
            idle_wakes: std.atomic.Value(usize).init(0),
            has_spare_threads: config.spare_threads,
        };
    }

    ~init() { _.drainAll(); }

    fn named(*_, pool_name: string) { _.name = pool_name; }
    fn withoutSpareThreads(*_) { _.has_spare_threads = false; }
    fn maxThreads(): usize { return _.max_threads_limit; }
    fn allowedThreads(): usize { return _.allowed_count.load(.seq_cst); }
    fn startedThreads(): usize { return _.started_count.load(.seq_cst); }

    fn availableThreads(): usize {
        const allowed = _.allowed_count.load(.seq_cst);
        const active = _.active_count.load(.seq_cst);
        return if (allowed > active) allowed - active else 0;
    }

    fn limitThreads(*_, limit: usize) {
        const clamped = if (limit > _.max_threads_limit) _.max_threads_limit else limit;
        _.allowed_count.store(clamped, .seq_cst);
    }

    fn allowThreads(*_, count: usize) {
        const clamped = if (count > _.max_threads_limit) _.max_threads_limit else count;
        _.allowed_count.store(clamped, .seq_cst);
        _.drainWithinLimit();
    }

    fn ensureWorkerStarted(*_) {
        const allowed = _.allowed_count.load(.seq_cst);
        let cur = _.started_count.load(.seq_cst);
        while (cur < allowed) {
            if (prev := _.started_count.cmpxchgWeak(cur, cur + 1, .seq_cst, .seq_cst)) {
                cur = prev;
            } else {
                break;
            }
        }
    }

    fn schedule(*_, move batch: TaskBatch) {
        let mut_batch = move batch;
        _.queue_mutex.lock();
        while (node := mut_batch.pop()) {
            _.queued.push(node);
        }
        _.queue_mutex.unlock();
        _.drainWithinLimit();
    }

    fn scheduleInsidePool(*_, move batch: TaskBatch) { _.schedule(move batch); }

    fn drainWithinLimit(*_) {
        while (true) {
            const allowed = _.allowed_count.load(.seq_cst);
            const active = _.active_count.load(.seq_cst);
            if (active >= allowed) return;
            _.queue_mutex.lock();
            const next_node = _.queued.pop();
            _.queue_mutex.unlock();
            if (node := next_node) {
                _.ensureWorkerStarted();
                * = _.active_count.fetchAdd(1, .seq_cst);
                unsafe {
                    if (cb := node.callback) cb(node);
                }
                * = _.active_count.fetchSub(1, .seq_cst);
            } else {
                return;
            }
        }
    }

    fn drainAll(*_) {
        while (true) {
            _.queue_mutex.lock();
            const next_node = _.queued.pop();
            _.queue_mutex.unlock();
            if (node := next_node) {
                unsafe {
                    if (cb := node.callback) cb(node);
                }
            } else {
                return;
            }
        }
    }

    fn wakeForIdleEvents(*_) {
        * = _.idle_wakes.fetchAdd(1, .seq_cst);
        _.drainWithinLimit();
    }

    fn each(*_, count: usize, ctx: *!, work: WorkFn) {
        if (count == 0) return;
        if (_.allowed_count.load(.seq_cst) > 0) _.ensureWorkerStarted();
        let i: usize = 0;
        while (i < count) : (i += 1) {
            work(ctx, i);
        }
    }
}

pub struct ChecksNow {
    state: std.atomic.Value(u64) = std.atomic.Value(u64).init(0),
    static fn none(): ChecksNow { return ChecksNow{}; }
}

pub struct RunsNow {
    checks: *ChecksNow!,

    static fn begin(checks: *ChecksNow, keeps_release: bool): RunsNow {
        const flag: u64 = if (keeps_release) 1 else 0;
        let cur = checks.state.load(.seq_cst);
        while (true) {
            const count = cur >> 1;
            const next = ((count + 1) << 1) | (cur & 1) | flag;
            if (prev := checks.state.cmpxchgWeak(cur, next, .seq_cst, .seq_cst)) {
                cur = prev;
            } else {
                break;
            }
        }
        return RunsNow{ checks: unsafe { checks as *ChecksNow! } };
    }

    fn end(move _): bool? {
        let cur = unsafe { _.checks.state.load(.seq_cst) };
        while (true) {
            const count = cur >> 1;
            const flag = (cur & 1) != 0;
            if (count <= 1) {
                const next: u64 = 0;
                if (prev := unsafe { _.checks.state.cmpxchgWeak(cur, next, .seq_cst, .seq_cst) }) {
                    cur = prev;
                } else {
                    return flag;
                }
            } else {
                const next = ((count - 1) << 1) | (cur & 1);
                if (prev := unsafe { _.checks.state.cmpxchgWeak(cur, next, .seq_cst, .seq_cst) }) {
                    cur = prev;
                } else {
                    return null;
                }
            }
        }
    }
}

let global_active_builds: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);

pub struct BuildNow {
    active: bool = true,

    static fn begin(): BuildNow {
        * = global_active_builds.fetchAdd(1, .seq_cst);
        return BuildNow{ active: true };
    }

    ~init() {
        if (_.active) {
            _.active = false;
            * = global_active_builds.fetchSub(1, .seq_cst);
        }
    }
}

pub struct PoolOfChecks {
    pool: *RegionPool!,
    for_builds: bool = false,
    mutex: std.Thread.Mutex = .{},
    allowed: usize = 0,

    static fn init(pool: *RegionPool): PoolOfChecks {
        return PoolOfChecks{ pool: unsafe { pool as *RegionPool! }, for_builds: false, allowed: 0 };
    }

    static fn ofBuilds(pool: *RegionPool): PoolOfChecks {
        return PoolOfChecks{ pool: unsafe { pool as *RegionPool! }, for_builds: true, allowed: 0 };
    }

    fn addThreads(*_, delta: usize) {
        _.mutex.lock();
        defer _.mutex.unlock();
        _.allowed += delta;
        _.applyLocked();
    }

    fn removeThreads(*_, delta: usize) {
        _.mutex.lock();
        defer _.mutex.unlock();
        _.allowed = if (_.allowed > delta) _.allowed - delta else 0;
        _.applyLocked();
    }

    fn currentAllowed(*_): usize {
        _.mutex.lock();
        defer _.mutex.unlock();
        return _.allowed;
    }

    fn applyLocked(*_) {
        unsafe {
            const p = _.pool;
            if (_.allowed == 0) {
                if (!_.for_builds || global_active_builds.load(.seq_cst) == 0) {
                    p.allowThreads(p.maxThreads());
                }
                return;
            }
            if (_.for_builds && global_active_builds.load(.seq_cst) > 0) {
                const cur = p.allowedThreads();
                if (cur > _.allowed && cur > 4) return;
            }
            p.limitThreads(_.allowed);
        }
    }
}

pub struct AllowedThreads {
    checks: (*PoolOfChecks!)? = null,
    count: usize = 0,

    static fn init(checks: (*PoolOfChecks!)?, count: usize): AllowedThreads {
        if (c := checks) unsafe { c.addThreads(count); }
        return AllowedThreads{ checks: checks, count: count };
    }

    ~init() {
        if (_.count > 0) {
            if (c := _.checks) unsafe { c.removeThreads(_.count); }
            _.count = 0;
        }
    }
}

pub struct FittedThreads {
    checks: (*PoolOfChecks!)? = null,
    bytes_read: std.atomic.Value(usize) = std.atomic.Value(usize).init(0),
    granted: std.atomic.Value(usize) = std.atomic.Value(usize).init(FOR_ANY_CHECK),
    released: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),

    static fn init(checks: (*PoolOfChecks!)?): FittedThreads {
        if (c := checks) unsafe { c.addThreads(FOR_ANY_CHECK); }
        return FittedThreads{
            checks: checks,
            bytes_read: std.atomic.Value(usize).init(0),
            granted: std.atomic.Value(usize).init(FOR_ANY_CHECK),
            released: std.atomic.Value(bool).init(false),
        };
    }

    ~init() { _.releaseThreads(); }

    fn didRead(*_, bytes: usize) {
        if (_.released.load(.seq_cst)) return;
        const total = _.bytes_read.fetchAdd(bytes, .seq_cst) + bytes;
        const wanted = FOR_ANY_CHECK + (total / SOURCE_BYTES_PER_THREAD);
        let cur = _.granted.load(.seq_cst);
        while (wanted > cur) {
            if (prev := _.granted.cmpxchgWeak(cur, wanted, .seq_cst, .seq_cst)) {
                cur = prev;
            } else {
                const delta = wanted - cur;
                if (c := _.checks) unsafe { c.addThreads(delta); }
                break;
            }
        }
    }

    fn releaseThreads(*_) {
        if (!_.released.swap(true, .seq_cst)) {
            const held = _.granted.swap(0, .seq_cst);
            if (held > 0) {
                if (c := _.checks) unsafe { c.removeThreads(held); }
            }
        }
    }

    fn grantedThreads(): usize { return _.granted.load(.seq_cst); }
}

pub struct ReleaseThreadsGuard {
    fitted: (*FittedThreads!)? = null,

    static fn init(fitted: *FittedThreads): ReleaseThreadsGuard {
        return ReleaseThreadsGuard{ fitted: unsafe { fitted as *FittedThreads! } };
    }

    ~init() {
        if (f := _.fitted) {
            unsafe { f.releaseThreads(); }
            _.fitted = null;
        }
    }
}

pub struct ParallelRegion {
    caches: *ThreadCaches!,
    count: usize = 0,
    chunk: usize = 1,
    next_index: std.atomic.Value(usize) = std.atomic.Value(usize).init(0),
    work_ctx: *!,
    work_fn: WorkFn,

    static fn init(caches: *ThreadCaches, count: usize, chunk: usize, work_ctx: *!, work_fn: WorkFn): ParallelRegion {
        return ParallelRegion{
            caches: unsafe { caches as *ThreadCaches! },
            count: count,
            chunk: if (chunk == 0) 1 else chunk,
            next_index: std.atomic.Value(usize).init(0),
            work_ctx: work_ctx,
            work_fn: work_fn,
        };
    }

    fn runLoop(*_) {
        while (true) {
            const start = _.next_index.fetchAdd(_.chunk, .seq_cst);
            if (start >= _.count) break;
            const end_raw = start + _.chunk;
            const end = if (end_raw > _.count) _.count else end_raw;
            let idx = start;
            while (idx < end) : (idx += 1) {
                _.work_fn(_.work_ctx, idx);
            }
        }
    }
}

pub struct JoinableRegion {
    region: *ParallelRegion!,
    state: std.atomic.Value(u32) = std.atomic.Value(u32).init(0),
    fitted: (*FittedThreads!)? = null,
    asked: std.atomic.Value(usize) = std.atomic.Value(usize).init(1),
    most: usize = 8,

    fn scheduleHelpers(*_, count: usize) {
        const cur = _.asked.load(.seq_cst);
        const cap = if (cur + count > _.most) _.most - cur else count;
        * = _.asked.fetchAdd(cap, .seq_cst);
    }

    fn closeAndWaitForHelpers(*_) {
        _.state.store(1, .seq_cst);
        unsafe { _.region.runLoop(); }
    }
}

let global_dedicated_pool_name: string = "Bun Compile";
let global_lowering_pool_name: string = "Bun Compile";
let global_region_pool_ptr: (*RegionPool!)? = null;
let global_test_pool_ptr: (*RegionPool!)? = null;

pub fn useDedicatedPool(name: string) { global_dedicated_pool_name = name; }
pub fn usePoolForLowering(name: string) { global_lowering_pool_name = name; }
pub fn setRegionPool(pool: (*RegionPool!)?) { global_region_pool_ptr = pool; }
pub fn setTestPool(pool: (*RegionPool!)?) { global_test_pool_ptr = pool; }

pub fn activeRegionPool(): (*RegionPool!)? {
    if (tp := global_test_pool_ptr) return tp;
    return global_region_pool_ptr;
}

pub fn askIdleThreadsToJoin() {
    if (p := activeRegionPool()) unsafe { p.wakeForIdleEvents(); }
}

pub fn forEachParallelWhile(
    caches: *ThreadCaches,
    threads: usize,
    count: usize,
    chunk: usize,
    work_ctx: *!,
    work_fn: WorkFn,
    meanwhile_ctx: *!,
    meanwhile_fn: VoidFn,
) {
    * = threads;
    let region = ParallelRegion.init(caches, count, chunk, work_ctx, work_fn);
    meanwhile_fn(meanwhile_ctx);
    region.runLoop();
}

pub fn forEachParallelInRuns(
    caches: *ThreadCaches,
    threads: usize,
    count: usize,
    chunk: usize,
    work_ctx: *!,
    work_fn: WorkFn,
) {
    let dummy: u8 = 0;
    const noop_fn: VoidFn = noopCallback;
    forEachParallelWhile(caches, threads, count, chunk, work_ctx, work_fn, unsafe { &dummy as *! }, noop_fn);
}

pub fn forEachFitted(
    caches: *ThreadCaches,
    fitted: *FittedThreads,
    threads: usize,
    count: usize,
    chunk: usize,
    work_ctx: *!,
    work_fn: WorkFn,
    meanwhile_ctx: *!,
    meanwhile_fn: VoidFn,
) {
    const allowed = fitted.grantedThreads();
    const effective = if (threads < allowed) threads else allowed;
    forEachParallelWhile(caches, effective, count, chunk, work_ctx, work_fn, meanwhile_ctx, meanwhile_fn);
}

fn noopCallback(ctx: *!) { * = ctx; }

pub struct OneThreadResult {
    has_first: bool = false,
    has_second: bool = false,
}

struct OneThreadAdapter {
    first_ctx: *!,
    first_fn: VoidFn,
    first_done: bool = false,
    second_ctx: *!,
    second_fn: VoidFn,
    second_done: bool = false,
}

fn runOneThreadAdapter(ctx: *!, index: usize) {
    * = index;
    unsafe {
        let adapter = ctx as *OneThreadAdapter!;
        if (!adapter.first_done) {
            adapter.first_fn(adapter.first_ctx);
            adapter.first_done = true;
        }
    }
}

fn runMeanwhileAdapter(ctx: *!) {
    unsafe {
        let adapter = ctx as *OneThreadAdapter!;
        if (!adapter.second_done) {
            adapter.second_fn(adapter.second_ctx);
            adapter.second_done = true;
        }
    }
}

pub fn runOnOneThreadWhile(
    caches: *ThreadCaches,
    on_one_thread_ctx: *!,
    on_one_thread_fn: VoidFn,
    meanwhile_ctx: *!,
    meanwhile_fn: VoidFn,
): OneThreadResult {
    let adapter = OneThreadAdapter{
        first_ctx: on_one_thread_ctx,
        first_fn: on_one_thread_fn,
        second_ctx: meanwhile_ctx,
        second_fn: meanwhile_fn,
    };
    const raw_adapter = unsafe { &adapter as *! };
    forEachParallelWhile(caches, 1, 1, 1, raw_adapter, runOneThreadAdapter, raw_adapter, runMeanwhileAdapter);
    return OneThreadResult{ has_first: adapter.first_done, has_second: adapter.second_done };
}

pub fn runOnThreadsWhile(
    caches: *ThreadCaches,
    threads: usize,
    count: usize,
    work_ctx: *!,
    work_fn: WorkFn,
    meanwhile_ctx: *!,
    meanwhile_fn: VoidFn,
) {
    forEachParallelWhile(caches, threads, count, 1, work_ctx, work_fn, meanwhile_ctx, meanwhile_fn);
}

@c pub struct RegionExternCall {
    task: TaskNode,
    run: ExternRunFn,
    argument: *!,
}

fn invokeExternCall(task: *TaskNode!) {
    unsafe {
        const call_ptr = task as *RegionExternCall!;
        const run_fn = call_ptr.run;
        const arg = call_ptr.argument;
        std.heap.c_allocator.destroy(call_ptr);
        run_fn(arg);
    }
}

pub fn runOnRegionThread(run: ExternRunFn, argument: *!) {
    unsafe {
        const call_ptr = std.heap.c_allocator.create(RegionExternCall) catch @panic("OOM");
        call_ptr.* = RegionExternCall{
            task: TaskNode{ next: null, callback: invokeExternCall },
            run: run,
            argument: argument,
        };
        let batch = TaskBatch.fromNode(&call_ptr.task as *TaskNode!);
        if (pool := activeRegionPool()) {
            pool.schedule(move batch);
        } else {
            invokeExternCall(&call_ptr.task as *TaskNode!);
        }
    }
}

pub fn dropOnRegionThread(value_ptr: *!, drop_fn: ExternRunFn) {
    runOnRegionThread(drop_fn, value_ptr);
}

pub fn wakeIdleRegionThreads() {
    if (pool := activeRegionPool()) unsafe { pool.wakeForIdleEvents(); }
}

fn visitCountWork(ctx: *!, idx: usize) {
    unsafe {
        let ptr = ctx as [*]usize!;
        ptr[idx] += 1;
    }
}

fn incUsizeCallback(ctx: *!) {
    unsafe {
        let ptr = ctx as *usize!;
        ptr.* += 1;
    }
}

pub fn testRegionsVisitEachIndexOnce(): bool {
    let caches = ThreadCaches.init();
    let visits = VecBuf<usize>{};
    let i: usize = 0;
    while (i < 64) : (i += 1) visits.push(0);
    const raw_visits = unsafe { visits.ptr.? as *! };
    forEachParallelInRuns(*caches, 8, 64, 7, raw_visits, visitCountWork);
    for (v of visits.slice()) {
        if (v != 1) return false;
    }
    return true;
}

pub fn testChecksAddUpThreads(): bool {
    let pool = RegionPool.init(PoolConfig{ max_threads: 64 });
    let checks = PoolOfChecks.init(*pool);
    const checks_ptr: (*PoolOfChecks!)? = unsafe { &checks as *PoolOfChecks! };
    {
        let first = FittedThreads.init(checks_ptr);
        if (pool.allowedThreads() != FOR_ANY_CHECK) return false;
        {
            let second = AllowedThreads.init(checks_ptr, 2);
            if (pool.allowedThreads() != FOR_ANY_CHECK + 2) return false;
            first.didRead(3 * SOURCE_BYTES_PER_THREAD);
            if (pool.allowedThreads() != FOR_ANY_CHECK + 5) return false;
            drop(first);
            if (pool.allowedThreads() != 2) return false;
            drop(second);
        }
    }
    return pool.allowedThreads() == pool.maxThreads();
}

pub fn testRunsNowKeepsRelease(): bool {
    let checks = ChecksNow.none();
    const first = RunsNow.begin(*checks, true);
    const second = RunsNow.begin(*checks, false);
    if (first.end() != null) return false;
    if (second.end() != true) return false;
    const third = RunsNow.begin(*checks, true);
    if (third.end() != true) return false;
    const fourth = RunsNow.begin(*checks, false);
    return fourth.end() == false;
}

pub fn testBuildNowLimitsPool(): bool {
    let pool = RegionPool.init(PoolConfig{ max_threads: 64 });
    let checks = PoolOfChecks.ofBuilds(*pool);
    const checks_ptr: (*PoolOfChecks!)? = unsafe { &checks as *PoolOfChecks! };
    {
        let build = BuildNow.begin();
        pool.limitThreads(4);
        {
            let check1 = FittedThreads.init(checks_ptr);
            if (pool.allowedThreads() != FOR_ANY_CHECK) return false;
            check1.didRead(3 * SOURCE_BYTES_PER_THREAD);
            if (pool.allowedThreads() != FOR_ANY_CHECK + 3) return false;
            drop(check1);
        }
        pool.allowThreads(32);
        {
            let check2 = FittedThreads.init(checks_ptr);
            if (pool.allowedThreads() != 32) return false;
            drop(check2);
        }
        drop(build);
    }
    {
        let check3 = FittedThreads.init(checks_ptr);
        if (pool.allowedThreads() != FOR_ANY_CHECK) return false;
        drop(check3);
    }
    return pool.allowedThreads() == pool.maxThreads();
}

pub fn testQueuedHelperRelease(): bool {
    let pool = RegionPool.init(PoolConfig{ max_threads: 1 });
    let checks = PoolOfChecks.init(*pool);
    const checks_ptr: (*PoolOfChecks!)? = unsafe { &checks as *PoolOfChecks! };
    let fitted = FittedThreads.init(checks_ptr);
    {
        let guard = ReleaseThreadsGuard.init(*fitted);
        drop(guard);
    }
    if (checks.currentAllowed() != 0) return false;
    let later = FittedThreads.init(checks_ptr);
    if (checks.currentAllowed() != FOR_ANY_CHECK) return false;
    drop(later);
    return checks.currentAllowed() == 0;
}

pub fn testOneThreadWhileHelper(): bool {
    let caches = ThreadCaches.init();
    let a: usize = 0;
    let b: usize = 0;
    const res = runOnOneThreadWhile(
        *caches,
        unsafe { &a as *! },
        incUsizeCallback,
        unsafe { &b as *! },
        incUsizeCallback,
    );
    return res.has_first && res.has_second && a == 1 && b == 1;
}
