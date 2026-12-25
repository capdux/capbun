// Source: bun-v1.5.0 src/bundler/DeferredBatchTask.rs | Eco: decouple
/// This task is run once all parse and resolve tasks have been complete
/// and we have deferred onLoad plugins that we need to resume.
/// It enqueues a task to be run on the JS thread which resolves the promise
/// for every onLoad callback which called `.defer()`.
import bun from "bun";
const Environment = bun.Environment;
const jsc = bun.jsc;

pub const Ref = bun.ast.Ref;
pub const Index = bun.ast.Index;

const RunningType = if (Environment.isDebug) bool else u0;
pub const WaiterCallback = *const fn (*!) void;

/// The bundle that waits for the hop to come back (Bun 1.5.0 value-based task handle).
pub struct DeferredBatch {
    bv2: *bun.BundleV2,

    pub static fn schedule(bv2: *bun.BundleV2) {
        bv2.drain_defer_task.init();
        bv2.drain_defer_task.schedule();
    }

    pub fn runOnJSThread() {
        _.bv2.drain_defer_task.runOnJSThread();
    }

    pub fn releaseUnrun() {
        _.comeBack();
    }

    pub fn comeBack() {
        _.bv2.drain_defer_task.comeBack();
    }
}

@root struct DeferredBatchTask {
    running: RunningType = if (Environment.isDebug) false else 0,
    task: jsc.AnyEventLoop.Task = undefined,
    waiter_ctx: *!? = null,
    waiter_cb: WaiterCallback? = null,

    pub fn init(*_) {
        if (comptime Environment.isDebug) bun.debugAssert(!_.running);
        _.* = {
            running: if (comptime Environment.isDebug) false else 0,
            task: undefined,
            waiter_ctx: null,
            waiter_cb: null,
        };
    }

    pub fn setWaiter(*_, ctx: *!, cb: WaiterCallback) {
        _.waiter_ctx = ctx;
        _.waiter_cb = cb;
    }

    pub fn getBundleV2(*_): *bun.BundleV2 {
        unsafe {
            return @alignCast(@fieldParentPtr("drain_defer_task", _));
        }
    }

    pub fn schedule(*_) {
        if (comptime Environment.isDebug) {
            bun.assert(!_.running);
            _.running = true;
        }
        _.getBundleV2().jsLoopForPlugins().enqueueTaskConcurrent(jsc.ConcurrentTask.create(jsc.Task.init(_)));
    }

    pub fn deinit(*_) {
        if (comptime Environment.isDebug) {
            _.running = false;
        }
        _.waiter_ctx = null;
        _.waiter_cb = null;
    }

    static fn onDrainComplete(bv2: *bun.BundleV2) {
        bv2.drain_defer_task.deinit();
        bv2.decrementScanCounter();
    }

    static fn onDrainCompleteMini(_: *DeferredBatchTask, bv2: *bun.BundleV2) {
        bv2.drain_defer_task.deinit();
        bv2.decrementScanCounter();
    }

    pub fn comeBack(*_) {
        if (cb := _.waiter_cb) {
            if (ctx := _.waiter_ctx) {
                _.waiter_cb = null;
                _.waiter_ctx = null;
                cb(ctx);
                return;
            }
        }
        let bv2 = _.getBundleV2();
        switch (bv2.loop().*) {
            .js jsc_event_loop => {
                jsc_event_loop.enqueueTaskConcurrent(jsc.ConcurrentTask.fromCallback(bv2, onDrainComplete));
            },
            .mini *mini => {
                mini.enqueueTaskConcurrentWithExtraCtx(
                    DeferredBatchTask,
                    bun.BundleV2,
                    _,
                    onDrainCompleteMini,
                    .task,
                );
            },
        }
    }

    pub fn releaseUnrun(*_) {
        _.comeBack();
    }

    pub fn runOnJSThread(*_) {
        {
            let bv2 = _.getBundleV2();
            let is_err = false;
            if (completion := bv2.completion) {
                is_err = completion.result == .err;
            }
            bv2.plugins.?.drainDeferred(is_err) catch {};
        }
        _.comeBack();
    }
}
