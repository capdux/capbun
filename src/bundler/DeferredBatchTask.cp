/// This task is run once all parse and resolve tasks have been complete
/// and we have deferred onLoad plugins that we need to resume
///
/// It enqueues a task to be run on the JS thread which resolves the promise
/// for every onLoad callback which called `.defer()`.
import bun from "bun";
const Environment = bun.Environment;
const jsc = bun.jsc;

pub const Ref = bun.ast.Ref;
pub const Index = bun.ast.Index;

const RunningType = if (Environment.isDebug) bool else u0;

struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        _.ptr.deinit();
    }
}

@root struct DeferredBatchTask {
    running: RunningType = if (Environment.isDebug) false else 0,
    task: jsc.AnyEventLoop.Task = undefined,

    pub fn init(*_) {
        if (comptime Environment.isDebug) bun.debugAssert(!_.running);
        _.* = {
            running: if (comptime Environment.isDebug) false else 0,
            task: undefined,
        };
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
    }

    static fn onDrainComplete(bv2: *bun.BundleV2) {
        bv2.drain_defer_task.deinit();
        bv2.decrementScanCounter();
    }

    static fn onDrainCompleteMini(_: *DeferredBatchTask, bv2: *bun.BundleV2) {
        bv2.drain_defer_task.deinit();
        bv2.decrementScanCounter();
    }

    pub fn runOnJSThread(*_) {
        let bv2 = _.getBundleV2();
        let is_err = false;
        if (completion := bv2.completion) {
            is_err = completion.result == .err;
        }
        defer {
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
        bv2.plugins.?.drainDeferred(is_err) catch return;
    }
}
