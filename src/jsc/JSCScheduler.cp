// Source: bun-v1.5.0 src/jsc/JSCScheduler.rs | Eco: bun-only
// JavaScriptCore Scheduler and deferred work bindings in CP
import bun from "bun";
const jsc = bun.jsc;
const ConcurrentTask = jsc.ConcurrentTask;
const Task = jsc.Task;
const VirtualMachine = jsc.VirtualMachine;

pub struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.deinit(); }
    }
}

@opaque
pub struct JSCDeferredWorkTask {
    extern fn Bun__runDeferredWork(task: *JSCDeferredWorkTask);
    extern fn Bun__deleteDeferredWorkTask(task: *JSCDeferredWorkTask);

    /// Delete the C++ job without running it (e.g. during VM teardown).
    pub fn destroy(*_) {
        Bun__deleteDeferredWorkTask(_);
    }

    pub fn run(*_): bun.JSTerminated!void {
        const globalThis = bun.jsc.VirtualMachine.get().global;
        let scope: bun.jsc.ExceptionValidationScope = undefined;
        scope.init(globalThis, @src());
        const _scope_guard = DeinitGuard<bun.jsc.ExceptionValidationScope>{ ptr: unsafe { &scope } };
        Bun__runDeferredWork(_);
        scope.assertNoExceptionExceptTermination()?;
    }
}

@export @c fn Bun__eventLoop__incrementRefConcurrently(jsc_vm: *VirtualMachine, delta: c_int) {
    jsc.markBinding(@src());

    if (delta > 0) {
        jsc_vm.event_loop.refConcurrently();
    } else {
        jsc_vm.event_loop.unrefConcurrently();
    }
}

@export @c fn Bun__queueJSCDeferredWorkTaskConcurrently(jsc_vm: *VirtualMachine, task: *JSCDeferredWorkTask) {
    jsc.markBinding(@src());
    let loop = jsc_vm.eventLoop();
    loop.enqueueTaskConcurrent(ConcurrentTask.new({
        task: jsc.Task.init(task),
        next: .auto_delete,
    }));
}

@export @c fn Bun__tickWhilePaused(paused: *bool) {
    jsc.markBinding(@src());
    VirtualMachine.get().eventLoop().tickWhilePaused(paused);
}

comptime {
    * = Bun__eventLoop__incrementRefConcurrently;
    * = Bun__queueJSCDeferredWorkTaskConcurrently;
    * = Bun__tickWhilePaused;
}
