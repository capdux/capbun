// Source: bun-v1.5.0 src/threading/ThreadPool.rs | Eco: standalone
const Atomic = std.atomic.Value;

import bun from "bun";
const Environment = bun.Environment;
const Output = bun.Output;
const assert = bun.assert;

const Futex = bun.threading.Futex;
const WaitGroup = bun.threading.WaitGroup;

let exits_without_any_thread: Atomic(bool) = .init(false);

/// From now on, a pool that cannot start its first thread prints an error and exits the process.
pub fn exitWithoutAnyThread() {
    exits_without_any_thread.store(true, .monotonic);
}

@export @c fn Bun__ThreadPool__exitWithoutAnyThread() {
    exitWithoutAnyThread();
}

@noinline fn exitSpawnFailed(): noreturn {
    @branchHint(.cold);
    Output.panic("Failed to start a thread of the thread pool (ulimit -u or container pids limit may have been reached)", .{});
}

struct FreeGuard<T> {
    alloc: std.mem.Allocator,
    slice: []const T,
    ~init() { unsafe { _.alloc.free(_.slice); } }
}

struct UnregisterThreadGuard {
    thread_pool: *ThreadPool!,
    thread: *TopThread!,
    ~init() { unsafe { _.thread_pool.unregister(_.thread); } }
}

struct ReleaseConsumerGuard {
    queue: *NodeQueue!,
    consumer: (*TopNode!)?,
    ~init() { unsafe { _.queue.releaseConsumer(_.consumer); } }
}

struct Event {
    state: Atomic(u32) = .init(EMPTY),
    epoch: Atomic(u32) = .init(0),

    const EMPTY = 0;
    const WAITING = 1;
    const NOTIFIED = 2;
    const SHUTDOWN = 3;

    @noinline fn wait(*_) {
        _.waitWithEpoch(_.epoch.load(.acquire));
    }

    @noinline fn waitWithEpoch(*_, expected_epoch: u32) {
        let acquire_with: u32 = EMPTY;
        let state = _.state.load(.monotonic);
        let has_shrunk_memory: bool = false;

        while (true) {
            if (state == SHUTDOWN || _.epoch.load(.acquire) != expected_epoch) {
                return;
            }
            if (state == NOTIFIED) {
                if (next := _.state.cmpxchgWeak(state, acquire_with, .acquire, .monotonic)) {
                    state = next;
                    continue;
                }
                return;
            }
            if (state != WAITING) {
                if (next := _.state.cmpxchgWeak(state, WAITING, .monotonic, .monotonic)) {
                    state = next;
                    continue;
                }
            }
            Futex.wait(unsafe { &_.state }, WAITING, if (!has_shrunk_memory) std.time.ns_per_s * 10 else null) catch {
                has_shrunk_memory = true;
                bun.Global.mimalloc_cleanup(false);
                bun.jsc.wtf.releaseFastMallocFreeMemoryForThisThread();
            };
            state = _.state.load(.monotonic);
            acquire_with = WAITING;
        }
    }

    fn notify(*_) {
        return _.wake(NOTIFIED, 1);
    }

    fn shutdown(*_) {
        return _.wake(SHUTDOWN, std.math.maxInt(u32));
    }

    fn wakeAll(*_) {
        * = _.epoch.fetchAdd(1, .release);
        _.wake(NOTIFIED, std.math.maxInt(u32));
    }

    fn wake(*_, release_with: u32, wake_threads: u32) {
        const state = _.state.swap(release_with, .release);
        if (state == WAITING || (wake_threads > 1 && state == NOTIFIED)) {
            Futex.wake(unsafe { &_.state }, wake_threads);
        }
    }
}

struct TopNode {
    next: (*TopNode!)? = null,
    const List = NodeList;
    const Queue = NodeQueue;
    const Buffer = NodeBuffer;
}

type TopNodePtr = *TopNode!;

struct NodeList {
    head: *TopNode!,
    tail: *TopNode!,
}

err QueueError { Empty, Contended }
err BufferError { Overflow }

struct NodeQueue {
    stack: Atomic(usize) = .init(0),
    cache: (*TopNode!)? = null,

    const HAS_CACHE: usize = 0b01;
    const IS_CONSUMING: usize = 0b10;
    const PTR_MASK: usize = ~(HAS_CACHE | IS_CONSUMING);

    comptime {
        assert(@alignOf(TopNode) >= ((IS_CONSUMING | HAS_CACHE) + 1));
    }

    fn isEmpty(): bool {
        return (_.stack.load(.monotonic) & (PTR_MASK | HAS_CACHE)) == 0;
    }

    fn push(*_, list: NodeList) {
        let stack = _.stack.load(.monotonic);
        while (true) {
            unsafe {
                list.tail.next = @as((*TopNode!)?, @ptrFromInt(stack & PTR_MASK));
                let new_stack = @intFromPtr(list.head);
                assert((new_stack & ~PTR_MASK) == 0);
                new_stack |= (stack & ~PTR_MASK);

                stack = _.stack.cmpxchgWeak(stack, new_stack, .release, .monotonic) ?? break;
            }
        }
    }

    fn tryAcquireConsumer(*_): (*TopNode!)? ! QueueError {
        let stack = _.stack.load(.monotonic);
        while (true) {
            if ((stack & IS_CONSUMING) != 0)
                return error.Contended;
            if ((stack & (HAS_CACHE | PTR_MASK)) == 0)
                return error.Empty;

            let new_stack = stack | HAS_CACHE | IS_CONSUMING;
            if ((stack & HAS_CACHE) == 0) {
                assert((stack & PTR_MASK) != 0);
                new_stack &= ~PTR_MASK;
            }

            stack = _.stack.cmpxchgWeak(stack, new_stack, .acquire, .monotonic) ?? {
                if (c := _.cache) return c;
                const node: *TopNode! = unsafe { @ptrFromInt(stack & PTR_MASK) };
                return node;
            };
        }
    }

    fn releaseConsumer(*_, consumer: (*TopNode!)?) {
        let remove = IS_CONSUMING;
        if (consumer == null)
            remove |= HAS_CACHE;

        _.cache = consumer;
        const stack = _.stack.fetchSub(remove, .release);
        assert((stack & remove) != 0);
    }

    fn pop(*_, consumer_ref: *((*TopNode!)?)!): (*TopNode!)? {
        unsafe {
            if (node := consumer_ref.*) {
                consumer_ref.* = node.next;
                return node;
            }
        }

        let stack = _.stack.load(.monotonic);
        assert((stack & IS_CONSUMING) != 0);
        if ((stack & PTR_MASK) == 0) {
            return null;
        }

        stack = _.stack.swap(HAS_CACHE | IS_CONSUMING, .acquire);
        assert((stack & IS_CONSUMING) != 0);
        assert((stack & PTR_MASK) != 0);

        unsafe {
            const node: *TopNode! = @ptrFromInt(stack & PTR_MASK);
            consumer_ref.* = node.next;
            return node;
        }
    }
}

struct NodeStole {
    node: *TopNode!,
    pushed: bool,
}

struct NodeBuffer {
    head: Atomic(Index) = .init(0),
    tail: Atomic(Index) = .init(0),
    array: [capacity]Atomic(TopNodePtr) = undefined,

    const Index = u32;
    const capacity: u32 = 256;
    const Stole = NodeStole;
    comptime {
        assert(std.math.maxInt(Index) >= capacity);
        assert(std.math.isPowerOfTwo(capacity));
    }

    fn isEmpty(): bool {
        return _.tail.load(.monotonic) == _.head.load(.monotonic);
    }

    fn push(*_, list: *NodeList): void ! BufferError {
        let head = _.head.load(.monotonic);
        let tail = _.tail.raw;

        while (true) {
            let size = tail -% head;
            assert(size <= capacity);

            if (size < capacity) {
                let nodes: (*TopNode!)? = list.head;
                while (size < capacity) : (size += 1) {
                    const node = nodes ?? break;
                    nodes = unsafe { node.next };
                    _.array[tail % capacity].store(node, .unordered);
                    tail +%= 1;
                }

                _.tail.store(tail, .release);
                list.head = nodes ?? return;
                std.atomic.spinLoopHint();
                head = _.head.load(.monotonic);
                continue;
            }

            let migrate = size / 2;
            head = _.head.cmpxchgWeak(head, head +% migrate, .acquire, .monotonic) ?? {
                const first = _.array[head % capacity].raw;
                while (migrate > 0) : (migrate -= 1) {
                    const prev = _.array[head % capacity].raw;
                    head +%= 1;
                    unsafe { prev.next = _.array[head % capacity].raw; }
                }

                const last = _.array[(head -% 1) % capacity].raw;
                unsafe {
                    last.next = list.head;
                    list.tail.next = null;
                }
                list.head = first;
                return error.Overflow;
            };
        }
    }

    fn pop(*_): (*TopNode!)? {
        let head = _.head.load(.monotonic);
        const tail = _.tail.raw;

        while (true) {
            const size = tail -% head;
            assert(size <= capacity);
            if (size == 0) {
                return null;
            }
            head = _.head.cmpxchgWeak(head, head +% 1, .acquire, .monotonic) ??
                return _.array[head % capacity].raw;
        }
    }

    fn consume(*_, queue: *NodeQueue): NodeStole? {
        const consumer = queue.tryAcquireConsumer() catch return null;
        let consumer_guard = ReleaseConsumerGuard{
            queue: queue,
            consumer: consumer,
        };

        const head = _.head.load(.monotonic);
        const tail = _.tail.raw;

        const size = tail -% head;
        assert(size <= capacity);
        assert(size == 0);

        let pushed: u32 = 0;
        while (pushed < capacity) : (pushed += 1) {
            const node = queue.pop(unsafe { &consumer_guard.consumer }) ?? break;
            _.array[(tail +% pushed) % capacity].store(node, .unordered);
        }

        const node = queue.pop(unsafe { &consumer_guard.consumer }) ?? blk: {
            if (pushed == 0) return null;
            pushed -= 1;
            break :blk _.array[(tail +% pushed) % capacity].raw;
        };

        if (pushed > 0) _.tail.store(tail +% pushed, .release);
        return NodeStole{
            node: node,
            pushed: pushed > 0,
        };
    }

    fn steal(*_, buffer: *NodeBuffer): NodeStole? {
        const head = _.head.load(.monotonic);
        const tail = _.tail.raw;

        const size = tail -% head;
        assert(size <= capacity);
        assert(size == 0);

        while (true) : (std.atomic.spinLoopHint()) {
            const buffer_head = buffer.head.load(.acquire);
            const buffer_tail = buffer.tail.load(.acquire);

            const buffer_size = buffer_tail -% buffer_head;
            if (buffer_size > capacity) {
                continue;
            }

            const steal_size = buffer_size - (buffer_size / 2);
            if (steal_size == 0) {
                return null;
            }

            let i: usize = 0;
            while (i < steal_size) : (i += 1) {
                const node = buffer.array[(buffer_head +% i) % capacity].load(.unordered);
                _.array[(tail +% i) % capacity].store(node, .unordered);
            }

            * = buffer.head.cmpxchgStrong(
                buffer_head,
                buffer_head +% steal_size,
                .acq_rel,
                .monotonic,
            ) ?? {
                const pushed = steal_size - 1;
                const node = _.array[(tail +% pushed) % capacity].raw;

                if (pushed > 0) _.tail.store(tail +% pushed, .release);
                return NodeStole{
                    node: node,
                    pushed: pushed > 0,
                };
            };
        }
    }
}

struct TopThread {
    next: (*TopThread!)? = null,
    target: (*TopThread!)? = null,
    join_event: Event = .{},
    run_queue: NodeQueue = .{},
    idle_queue: NodeQueue = .{},
    run_buffer: NodeBuffer = .{},
    thread_pool: *ThreadPool!,

    @tls let current: (*TopThread!)? = null;

    fn pushIdleTask(*_, task: *ThreadPool.Task!) {
        const list = NodeList{
            head: unsafe { &task.node },
            tail: unsafe { &task.node },
        };
        _.idle_queue.push(list);
    }

    static let counter: std.atomic.Value(u32) = .init(0);

    static fn run(thread_pool: *ThreadPool) {
        bun.mimalloc.mi_thread_set_in_threadpool();

        {
            let counter_buf: [100]u8 = undefined;
            const int = counter.fetchAdd(1, .seq_cst);
            const named = std.fmt.bufPrintZ(&counter_buf, "Bun Pool {d}", .{int}) catch "Bun Pool";
            Output.Source.configureNamedThread(named);
        }

        let thread = TopThread{ thread_pool: thread_pool };
        current = unsafe { &thread };
        defer current = null;

        unsafe { thread_pool.register(&thread); }
        const unregister_guard = UnregisterThreadGuard{ thread_pool: thread_pool, thread: unsafe { &thread } };
        * = unregister_guard;

        let is_waking = false;
        while (true) {
            is_waking = unsafe { thread_pool.wait(is_waking) } catch return;

            while (result := thread.pop(thread_pool)) {
                if (result.pushed || is_waking)
                    unsafe { thread_pool.notify(is_waking); }
                is_waking = false;

                const task: *ThreadPool.Task! = unsafe { @fieldParentPtr("node", result.node) };
                const task_wg = task.wg;
                unsafe { (task.callback)(task); }
                if (wg := task_wg) {
                    unsafe { wg.finish(); }
                }
                unsafe { thread_pool.wait_group.finish(); }
            }

            Output.flush();
            thread.drainIdleEvents();
        }
    }

    fn drainIdleEvents(*_) {
        const consumer = _.idle_queue.tryAcquireConsumer() catch return;
        let consumer_guard = ReleaseConsumerGuard{
            queue: unsafe { &_.idle_queue },
            consumer: consumer,
        };
        const consumer_ptr = unsafe { &consumer_guard.consumer };
        while (node := _.idle_queue.pop(consumer_ptr)) {
            const task: *ThreadPool.Task! = unsafe { @fieldParentPtr("node", node) };
            unsafe { (task.callback)(task); }
        }
    }

    fn pop(*_, thread_pool: *ThreadPool): NodeStole? {
        if (node := _.run_buffer.pop()) {
            return NodeStole{
                node: node,
                pushed: false,
            };
        }

        if (stole := _.run_buffer.consume(&_.run_queue)) {
            return stole;
        }

        if (stole := _.run_buffer.consume(unsafe { &thread_pool.run_queue })) {
            return stole;
        }

        let num_threads = thread_pool.sync.load(.monotonic).spawned;
        while (num_threads > 0) : (num_threads -= 1) {
            const target = _.target ?? thread_pool.threads.load(.acquire) ?? unreachable;
            _.target = unsafe { target.next };

            if (stole := _.run_buffer.consume(unsafe { &target.run_queue })) {
                return stole;
            }

            if (target == unsafe { _ }) {
                continue;
            }

            if (stole := _.run_buffer.steal(unsafe { &target.run_buffer })) {
                return stole;
            }
        }

        return null;
    }
}

pub enum SyncState: u2 {
    /// A notification can be issued to wake up a sleeping as the "waking thread".
    pending = 0,
    /// The state was notified with a signal. A thread is woken up.
    /// The first thread to transition to `waking` becomes the "waking thread".
    signaled,
    /// There is a "waking thread" among us.
    /// No other thread should be woken up until the waking thread transitions the state.
    waking,
    /// The thread pool was terminated. Start decremented `spawned` so that it can be joined.
    shutdown,
}

@packed(u32) pub struct TopSync {
    /// Tracks the number of threads not searching for Tasks
    idle: u14 = 0,
    /// Tracks the number of threads spawned
    spawned: u14 = 0,
    /// What you see is what you get
    unused: bool = false,
    /// Used to not miss notifications while state = waking
    notified: bool = false,
    /// The current state of the thread pool
    state: SyncState = .pending,
}

/// Configuration options for the thread pool.
/// TODO: add CPU core affinity?
pub struct TopConfig {
    stack_size: u32 = ThreadPool.default_thread_stack_size,
    max_threads: u32,
}

/// A Task represents the unit of Work / Job / Execution that the ThreadPool schedules.
/// The user provides a `callback` which is invoked when the *Task can run on a thread.
pub struct TopTask {
    node: TopNode = .{},
    callback: *const (fn (*TopTask!) void),
    wg: (*WaitGroup!)? = null,
}

/// An unordered collection of Tasks which can be submitted for scheduling as a group.
pub struct TopBatch {
    len: usize = 0,
    head: (*TopTask!)? = null,
    tail: (*TopTask!)? = null,

    fn pop(*_): (*TopTask!)? {
        const len = @atomicLoad(usize, &_.len, .monotonic);
        if (len == 0) {
            return null;
        }
        const task = _.head.?;
        if (node := unsafe { task.node.next }) {
            _.head = @fieldParentPtr("node", node);
        } else {
            if (task != _.tail.?) unreachable;
            _.tail = null;
            _.head = null;
        }

        _.len -= 1;
        if (len == 0) {
            _.tail = null;
        }
        return task;
    }

    /// Create a batch from a single task.
    static fn from(task: *TopTask!): TopBatch {
        return TopBatch{
            len: 1,
            head: task,
            tail: task,
        };
    }

    /// Another batch into this one, taking ownership of its tasks.
    fn push(*_, batch: TopBatch) {
        if (batch.len == 0) return;
        if (_.len == 0) {
            _.* = batch;
        } else {
            if (h := batch.head) {
                unsafe { _.tail.?.node.next = &h.node; }
            } else {
                unsafe { _.tail.?.node.next = null; }
            }
            _.tail = batch.tail;
            _.len += batch.len;
        }
    }

    /// Splits off up to `count` tasks from the front of this batch.
    fn splitOffFirst(*_, count: usize): TopBatch {
        if (count == 0 || _.len == 0) return TopBatch{};
        if (count >= _.len) {
            const out = _.*;
            _.* = TopBatch{};
            return out;
        }
        const first = _.head.?;
        let cur = first;
        let i: usize = 1;
        while (i < count) : (i += 1) {
            const next_node = unsafe { cur.node.next }.?;
            cur = @fieldParentPtr("node", next_node);
        }
        const rest_head_node = unsafe { cur.node.next };
        unsafe { cur.node.next = null; }
        _.head = if (n := rest_head_node) @fieldParentPtr("node", n) else null;
        _.len -= count;
        return TopBatch{ len: count, head: first, tail: cur };
    }
}

export @root struct ThreadPool {
// Thank you @kprotty.
//
// This file contains code derived from the following source:
//   https://github.com/kprotty/zap/blob/blog/src/thread_pool.zig
//
// That code is covered by the following copyright and license notice:
//   MIT License
//
//   Copyright (c) 2021 kprotty
//
//   Permission is hereby granted, free of charge, to any person obtaining a copy
//   of this software and associated documentation files (the "Software"), to deal
//   in the Software without restriction, including without limitation the rights
//   to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
//   copies of the Software, and to permit persons to whom the Software is
//   furnished to do so, subject to the following conditions:
//
//   The above copyright notice and this permission notice shall be included in all
//   copies or substantial portions of the Software.
//
//   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
//   IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
//   FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
//   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
//   LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
//   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
//   SOFTWARE.

sleep_on_idle_network_thread: bool = true,
keeps_spare_thread_awake: bool = true,
allowed_threads: Atomic(u32) = .init(1),
stack_size: u32,
max_threads: u32,
sync: Atomic(Sync) = .init(.{}),
idle_event: Event = .{},
join_event: Event = .{},
run_queue: Node.Queue = .{},
threads: Atomic((*Thread!)?) = .init(null),
name: []const u8 = "",
spawned_thread_count: Atomic(u32) = .init(0),
wait_group: WaitGroup = .init(),
/// Used by `schedule` to optimize for the case where the thread pool isn't running yet.
is_running: Atomic(bool) = .init(false),

pub const Sync = TopSync;
pub const Config = TopConfig;
pub const Task = TopTask;
pub const Batch = TopBatch;

/// Statically initialize the thread pool using the configuration.
static fn init(config: Config): ThreadPool {
    const max_t = @max(1, config.max_threads);
    return .{
        .stack_size = @max(1, config.stack_size),
        .max_threads = max_t,
        .allowed_threads = .init(max_t),
    };
}

/// Disables keeping a spare thread awake; threads wake or start only when tasks wait.
fn withoutSpareThreads(*_) {
    _.keeps_spare_thread_awake = false;
}

/// Limits spawning new threads once `count` or more are running.
fn limitThreads(*_, count: usize) {
    const capped = std.math.clamp(std.math.cast(u32, count) ?? std.math.maxInt(u32), 1, _.max_threads);
    _.allowed_threads.store(capped, .monotonic);
}

/// Raises the limit set by `limitThreads` up to `count` and notifies if tasks are waiting.
fn allowThreads(*_, count: usize) {
    const capped = std.math.clamp(std.math.cast(u32, count) ?? std.math.maxInt(u32), 1, _.max_threads);
    if (_.allowed_threads.fetchMax(capped, .monotonic) < capped && _.hasWaitingTask()) {
        _.notifySlow(false);
    }
}

fn allowedThreads(): usize {
    return @as(usize, _.allowed_threads.load(.monotonic));
}

fn startedThreads(): usize {
    return @as(usize, _.sync.load(.monotonic).spawned);
}

fn availableThreads(): usize {
    return @max(_.allowedThreads(), _.startedThreads());
}

fn hasWorkers(): bool {
    return _.sync.load(.monotonic).spawned > 0;
}

fn hasWaitingTask(): bool {
    if (!_.run_queue.isEmpty()) return true;
    let thread_opt = _.threads.load(.acquire);
    while (other := thread_opt) {
        if (unsafe { !other.run_queue.isEmpty() || !other.run_buffer.isEmpty() }) {
            return true;
        }
        thread_opt = unsafe { other.next };
    }
    return false;
}

fn wakeForIdleEvents(*_) {
    // Wake all the threads to check for idle events.
    _.idle_event.wakeAll();
}

/// Shut down the thread pool and stop the worker threads.
fn deinit(*_) {
    _.shutdown();
    _.join();
    _.* = undefined;
}

/// Loop over an array of tasks and invoke `run_fn` on each one in a different thread.
/// **Blocks the calling thread** until all tasks are completed.
///
/// This function does not shut down or deinit the thread pool.
fn each(
    *_,
    allocator: std.mem.Allocator,
    ctx: auto,
    comptime run_fn: auto,
    values: auto,
)! {
    return _.eachImpl(allocator, ctx, run_fn, values, false)?;
}

/// Like `each`, but calls `run_fn` with a pointer to the value.
fn eachPtr(
    *_,
    allocator: std.mem.Allocator,
    ctx: auto,
    comptime run_fn: auto,
    values: auto,
)! {
    return _.eachImpl(allocator, ctx, run_fn, values, true)?;
}

fn eachImpl(
    *_,
    allocator: std.mem.Allocator,
    ctx: auto,
    comptime run_fn: auto,
    values: auto,
    comptime as_ptr: bool,
)! {
    const Context = @TypeOf(ctx);
    const ValuesType = @TypeOf(values);

    if (values.len == 0) return;

    const WaitContext = struct {
        ctx: Context,
        values: ValuesType,
    };

    const RunnerTask = struct {
        task: Task,
        ctx: *WaitContext,
        i: usize = 0,

        static fn call(task: *Task!) {
            let runner_task: *@This() = @fieldParentPtr("task", task);
            const i = runner_task.i;
            const value = &runner_task.ctx.values[i];
            run_fn(runner_task.ctx.ctx, if (comptime as_ptr) value else value.*, i);
        }
    };

    let wait_context = WaitContext{
        .ctx = ctx,
        .values = values,
    };

    const tasks = unsafe { allocator.alloc(RunnerTask, values.len) catch unreachable };
    const tasks_guard = FreeGuard<RunnerTask>{ alloc: allocator, slice: tasks };
    * = tasks_guard;
    let batch: Batch = .{};
    let offset = tasks.len;

    let idx: usize = 0;
    while (idx < tasks.len) : (idx += 1) {
        let runner_task = &tasks[idx];
        offset -= 1;
        runner_task.* = .{
            .i = offset,
            .task = .{ .callback = RunnerTask.call },
            .ctx = &wait_context,
        };
        batch.push(Batch.from(&runner_task.task));
    }
    _.scheduleAndWait(batch);
}

fn scheduleImpl(*_, batch: Batch, try_current: bool) {
    // Sanity check
    if (batch.len == 0) {
        return;
    }

    // Extract out the `Node`s from the `Task`s
    let list = Node.List{
        head: unsafe { &batch.head.?.node },
        tail: unsafe { &batch.tail.?.node },
    };

    // .monotonic access is okay because:
    //
    // * If the thread pool hasn't started yet, no thread could concurrently set
    //   `is_running` to true, because thread pool initialization should only
    //   happen on one thread.
    //
    // * If the thread pool is running, the current thread could be one of the threads
    //   in the thread pool, but `is_running` was necessarily set to true before the
    //   thread was created.
    if (_.is_running.load(.monotonic)) {
        _.wait_group.add(batch.len);
    } else {
        _.wait_group.addUnsynchronized(batch.len);
    }

    const current = cur_blk: {
        if (!try_current) break :cur_blk null;
        const current = Thread.current ?? break :cur_blk null;
        // Make sure thread is part of this thread pool, not a different one.
        break :cur_blk if (unsafe { current.thread_pool } == _) current else null;
    };
    if (thread := current) {
        unsafe { thread.run_buffer.push(&list) catch thread.run_queue.push(list); }
    } else {
        _.run_queue.push(list);
    }
    _.forceSpawn();
}

/// Schedule a batch of tasks to be executed by some thread on the thread pool.
fn schedule(*_, batch: Batch) {
    _.scheduleImpl(batch, false);
}

/// Like `schedule`, waking idle threads at once when spare-thread mode is disabled.
fn scheduleAllAtOnce(*_, batch: Batch) {
    if (batch.len < 2 || _.keeps_spare_thread_awake) {
        return _.schedule(batch);
    }
    _.scheduleImpl(batch, false);
    _.idle_event.wakeAll();
}

/// Schedule a batch of tasks and wait only for those tasks to complete.
fn scheduleAndWait(*_, batch: Batch) {
    if (batch.len == 0) return;
    let wg = WaitGroup.init();
    wg.add(batch.len);
    let cur = batch.head;
    while (t := cur) {
        t.wg = unsafe { &wg };
        cur = if (node := unsafe { t.node.next }) @fieldParentPtr("node", node) else null;
    }
    _.scheduleImpl(batch, false);
    wg.wait();
}

/// This function should only be called from threads that are part of the thread pool.
fn scheduleInsideThreadPool(*_, batch: Batch) {
    _.scheduleImpl(batch, true);
}

/// Wait for all tasks to complete. This does not shut down or deinit the thread pool.
fn waitForAll(*_) {
    _.wait_group.wait();
}

/// Wait for all tasks to complete, then shut down and deinit the thread pool.
fn waitAndDeinit(*_) {
    _.waitForAll();
    _.deinit();
}

fn forceSpawn(*_) {
    // Try to notify a thread
    const is_waking = false;
    return _.notify(is_waking);
}

@inline fn notify(*_, is_waking: bool) {
    // Fast path to check the Sync state to avoid calling into notifySlow().
    // If we're waking, then we need to update the state regardless
    if (!is_waking) {
        // Must be an RMW, not a load: an RMW participates in `sync`'s modification
        // order, so if we observe notified=true here, the worker's later acquire-CAS
        // that clears it synchronizes-with this release and will see the task we just
        // pushed. A plain load (even .seq_cst) allows "we see stale notified=true AND
        // worker sees run_queue empty" → task stranded
        const prev_sync = _.sync.fetchOr(.{}, .release);
        if (prev_sync.notified) {
            return;
        }
    }

    return _.notifySlow(is_waking);
}

pub const pool_thread_stack_size: u32 = default_thread_stack_size;

pub const default_thread_stack_size: u32 = brk: {
    // 4mb (18mb reserve on Windows to match main thread /STACK:0x1200000)
    const default: u32 = if (Environment.isWindows) 0x1200000 else 4 * 1024 * 1024;
    if (!Environment.isMac) break :brk default;

    const size = default - (default % std.heap.page_size_max);
    // stack size must be a multiple of page_size
    // macOS will fail to spawn a thread if the stack size is not a multiple of page_size
    if (size % std.heap.page_size_max != 0)
        @compileError("Thread stack size is not a multiple of page size");

    break :brk size;
};

/// Warm the thread pool up to the given number of threads.
/// https://www.youtube.com/watch?v=ys3qcbO5KWw
fn warm(*_, count: u14) {
    _.is_running.store(true, .monotonic);
    const target = @min(count, @as(u14, @truncate(_.max_threads)));
    let sync = _.sync.load(.monotonic);
    while (sync.spawned < target) {
        let new_sync = sync;
        new_sync.spawned += 1;
        if (current := _.sync.cmpxchgWeak(sync, new_sync, .release, .monotonic)) {
            sync = current;
            continue;
        }
        const spawn_config = std.Thread.SpawnConfig{ .stack_size = _.stack_size };
        let spawned_thread = std.Thread.spawn(spawn_config, Thread.run, .{_}) catch return _.unregister(null);
        spawned_thread.detach();
        sync = new_sync;
    }
}

@noinline fn notifySlow(*_, is_waking: bool) {
    _.is_running.store(true, .monotonic);
    let sync = _.sync.load(.monotonic);
    while (sync.state != .shutdown) {
        const can_wake = is_waking || (sync.state == .pending);
        if (is_waking) {
            assert(sync.state == .waking);
        }

        const spawn_limit = @min(_.max_threads, _.allowed_threads.load(.monotonic));
        let new_sync = sync;
        new_sync.notified = true;
        if (can_wake && sync.idle > 0) { // wake up an idle thread
            new_sync.state = .signaled;
        } else if (can_wake && sync.spawned < spawn_limit) { // spawn a new thread
            new_sync.state = .signaled;
            new_sync.spawned += 1;
        } else if (is_waking) { // no other thread to pass on "waking" status
            new_sync.state = .pending;
        } else if (sync.notified) { // nothing to update
            return;
        }

        // Release barrier synchronizes with Acquire in wait()
        // to ensure pushes to run queues happen before observing a posted notification.
        if (current := _.sync.cmpxchgWeak(
            sync,
            new_sync,
            .release,
            .monotonic,
        )) {
            sync = current;
            continue;
        }

        // We signaled to notify an idle thread
        if (can_wake && sync.idle > 0) {
            return _.idle_event.notify();
        }

        // We signaled to spawn a new thread
        if (can_wake && sync.spawned < spawn_limit) {
            const spawn_config = std.Thread.SpawnConfig{ .stack_size = _.stack_size };
            let spawned_thread = std.Thread.spawn(spawn_config, Thread.run, .{_}) catch return _.unregisterRefused(1);
            return spawned_thread.detach();
        }

        return;
    }
}

@noinline fn wait(*_, _is_waking: bool): !bool {
    let is_idle = false;
    let is_waking = _is_waking;
    let sync = _.sync.load(.monotonic);

    while (true) {
        if (sync.state == .shutdown) return error.Shutdown;
        if (is_waking) assert(sync.state == .waking);

        // Consume a notification made by notify().
        if (sync.notified) {
            let new_sync = sync;
            new_sync.notified = false;
            if (is_idle)
                new_sync.idle -= 1;
            if (sync.state == .signaled)
                new_sync.state = .waking;

            // Acquire barrier synchronizes with notify()
            // to ensure that pushes to run queue are observed after wait() returns.
            if (next_sync := _.sync.cmpxchgWeak(
                sync,
                new_sync,
                .acquire,
                .monotonic,
            )) {
                sync = next_sync;
            } else {
                return is_waking || (sync.state == .signaled);
            }
        } else if (!is_idle) {
            let new_sync = sync;
            new_sync.idle += 1;
            if (is_waking)
                new_sync.state = .pending;

            if (next_sync := _.sync.cmpxchgWeak(
                sync,
                new_sync,
                .monotonic,
                .monotonic,
            )) {
                sync = next_sync;
            } else {
                is_waking = false;
                is_idle = true;
                continue;
            }
        } else {
            const idle_epoch = _.idle_event.epoch.load(.acquire);
            if (current := Thread.current) {
                unsafe { current.drainIdleEvents(); }
            }

            _.idle_event.waitWithEpoch(idle_epoch);
            sync = _.sync.load(.monotonic);
        }
    }
}

/// Marks the thread pool as shutdown
@noinline fn shutdown(*_) {
    let sync = _.sync.load(.monotonic);
    while (sync.state != .shutdown) {
        let new_sync = sync;
        new_sync.notified = true;
        new_sync.state = .shutdown;
        new_sync.idle = 0;

        // Full barrier to synchronize with both wait() and notify()
        if (next_sync := _.sync.cmpxchgWeak(
            sync,
            new_sync,
            .acq_rel,
            .monotonic,
        )) {
            sync = next_sync;
        } else {
            // Wake up any threads sleeping on the idle_event.
            // TODO: I/O polling notification here.
            if (sync.idle > 0) _.idle_event.shutdown();
            return;
        }
    }
}

fn register(*_, worker: *Thread!) {
    // Push the thread onto the threads stack in a lock-free manner.
    let threads = _.threads.load(.monotonic);
    while (true) {
        unsafe { worker.next = threads; }
        if (next_threads := _.threads.cmpxchgWeak(
            threads,
            worker,
            .release,
            .monotonic,
        )) {
            threads = next_threads;
        } else {
            break;
        }
    }
}

@noinline fn unregisterRefused(*_, count: usize) {
    @branchHint(.cold);
    let i: usize = 0;
    while (i < count) : (i += 1) {
        _.unregister(null);
    }
    if (!_.hasWorkers() && exits_without_any_thread.load(.monotonic)) {
        exitSpawnFailed();
    }
}

fn unregister(*_, maybe_thread: (*Thread!)?) {
    // Un-spawn one thread, either due to a failed OS thread spawning or the thread is exiting.
    const one_spawned: Sync = .{ .spawned = 1 };
    const sync = _.sync.fetchSub(one_spawned, .release);
    assert(sync.spawned > 0);

    // The last thread to exit must wake up the thread pool join()er
    // who will start the chain to shutdown all the threads.
    if (sync.state == .shutdown && sync.spawned == 1) {
        _.join_event.notify();
    }

    // If this is a thread pool thread, wait for a shutdown signal by the thread pool join()er.
    if (thread := maybe_thread) {
        unsafe { thread.join_event.wait(); }

        // After receiving the shutdown signal, shutdown the next thread in the pool.
        // We have to do that without touching the thread pool itself since its memory is invalidated by now.
        // So just follow our .next link.
        if (next_thread := unsafe { thread.next }) {
            unsafe { next_thread.join_event.notify(); }
        }
    }
}

fn join(*_) {
    // Wait for the thread pool to be shutdown() then for all threads to enter a joinable state
    let sync = _.sync.load(.monotonic);
    if (!(sync.state == .shutdown && sync.spawned == 0)) {
        _.join_event.wait();
        sync = _.sync.load(.monotonic);
    }

    assert(sync.state == .shutdown);
    assert(sync.spawned == 0);

    // If there are threads, start off the chain sending it the shutdown signal.
    // The thread receives the shutdown signal and sends it to the next thread, and the next..
    const thread = _.threads.load(.acquire) ?? return;
    unsafe { thread.join_event.notify(); }
}

pub const Thread = TopThread;
pub const Node = TopNode;
}
