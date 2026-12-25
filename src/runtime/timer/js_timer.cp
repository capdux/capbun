// Source: bun-v1.5.0 src/runtime/timer/js_timer.rs | Eco: bun-only

//! What `Timeout` and `Immediate` share.

pub type JSGlobalObject = *!?;
pub type JSValue = i64;
pub type VirtualMachinePtr = *!?;
pub type JsThreadPtr = *!?;
pub type ScriptTimerPtr = *!?;
pub type StrongPtr = *!?;
pub type TimerAllPtr = *!?;
pub type UwsLoopPtr = *!?;

pub const JSVALUE_ZERO: JSValue = 0;
pub const JSVALUE_UNDEFINED: JSValue = 0x0a;
pub const ASYNC_CALL_TYPE_DOM_TIMER: u32 = 1;

/// Script execution status matching `bun_jsc::ScriptExecutionStatus`.
pub enum ScriptExecutionStatus: u8 {
    Running = 0,
    Suspended = 1,
    Stopped = 2,
}

/// Queue in which an armed timer is currently waiting.
pub enum WaitsIn: u8 {
    Heap = 0,
    ImmediateQueue = 1,
}

pub @c {
    /// Whether the callback threw. `thrown` receives the exception; without it, it is reported as uncaught.
    fn Bun__JSTimeout__call(
        global: JSGlobalObject,
        timer: JSValue,
        callback: JSValue,
        arguments: JSValue,
        thrown: (*JSValue!)?,
    ): bool;
    fn Bun__VirtualMachine__get(): VirtualMachinePtr;
    fn Bun__VirtualMachine__global(vm: VirtualMachinePtr): JSGlobalObject;
    fn Bun__VirtualMachine__uwsLoop(vm: VirtualMachinePtr): UwsLoopPtr;
    fn Bun__VirtualMachine__timerAll(vm: VirtualMachinePtr): TimerAllPtr;
    fn Bun__VirtualMachine__scriptExecutionStatus(vm: VirtualMachinePtr): u8;
    fn Bun__VirtualMachine__isInspectorEnabled(vm: VirtualMachinePtr): bool;
    fn Bun__JsThread__vm(cx: JsThreadPtr): VirtualMachinePtr;
    fn Bun__JsThread__global(cx: JsThreadPtr): JSGlobalObject;
    fn Bun__ScriptTimer__hasOutlivedItsScript(timer: ScriptTimerPtr, vm: VirtualMachinePtr): bool;
    fn Bun__Strong__create(value: JSValue, global: JSGlobalObject): StrongPtr;
    fn Bun__Strong__get(root: StrongPtr): JSValue;
    fn Bun__Strong__deinit(root: StrongPtr);
    fn Bun__TimerAll__incrementTimerRef(timers: TimerAllPtr, delta: i32, loop: UwsLoopPtr);
    fn Bun__TimerAll__incrementImmediateRef(timers: TimerAllPtr, delta: i32, loop: UwsLoopPtr);
    fn Bun__Debugger__didScheduleAsyncCall(global: JSGlobalObject, call_type: u32, id: u64, single_shot: bool);
    fn Bun__Debugger__didCancelAsyncCall(global: JSGlobalObject, call_type: u32, id: u64);
    fn Bun__Debugger__willDispatchAsyncCall(global: JSGlobalObject, call_type: u32, id: u64);
    fn Bun__Debugger__didDispatchAsyncCall(global: JSGlobalObject, call_type: u32, id: u64);
}

/// Owning GC strong root with deterministic RAII release.
pub struct StrongRoot {
    ptr: StrongPtr = null,

    static fn create(value: JSValue, global: JSGlobalObject): StrongRoot {
        return StrongRoot{ ptr: unsafe { Bun__Strong__create(value, global) } };
    }

    fn get(): JSValue {
        if (p := _.ptr) {
            return unsafe { Bun__Strong__get(p) };
        }
        return JSVALUE_ZERO;
    }

    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { Bun__Strong__deinit(p); }
        }
    }
}

/// Keeps the event loop alive until dropped.
pub struct LoopHold {
    waits_in: WaitsIn = WaitsIn.Heap,
    active: bool = false,

    static fn create(vm: VirtualMachinePtr, waits_in: WaitsIn): LoopHold {
        LoopHold.count(vm, waits_in, 1);
        return LoopHold{ waits_in: waits_in, active: true };
    }

    static fn count(vm: VirtualMachinePtr, waits_in: WaitsIn, delta: i32) {
        const timers = unsafe { Bun__VirtualMachine__timerAll(vm) };
        const loop = unsafe { Bun__VirtualMachine__uwsLoop(vm) };
        switch (waits_in) {
            .Heap => unsafe { Bun__TimerAll__incrementTimerRef(timers, delta, loop); },
            .ImmediateQueue => unsafe { Bun__TimerAll__incrementImmediateRef(timers, delta, loop); },
        }
    }

    fn releaseNow(*_) {
        if (_.active) {
            _.active = false;
            const vm = unsafe { Bun__VirtualMachine__get() };
            LoopHold.count(vm, _.waits_in, -1);
        }
    }

    ~init() {
        _.releaseNow();
    }
}

/// What a timer owns for as long as it can fire.
pub struct Armed {
    root: StrongRoot,
    hold: LoopHold? = null,

    static fn create(this_val: JSValue, vm: VirtualMachinePtr): Armed {
        const global = unsafe { Bun__VirtualMachine__global(vm) };
        return Armed{
            root: StrongRoot.create(this_val, global),
            hold: null,
        };
    }

    fn thisValue(): JSValue {
        return _.root.get();
    }

    fn holdLoop(*_, vm: VirtualMachinePtr, waits_in: WaitsIn) {
        if (_.hold == null) {
            _.hold = LoopHold.create(vm, waits_in);
        }
    }

    fn releaseLoop(*_) {
        if (_.hold != null) {
            _.hold.?.releaseNow();
            _.hold = null;
        }
    }

    fn holdsLoop(): bool {
        return _.hold != null;
    }

    ~init() {
        _.releaseLoop();
        _.root.~init();
    }
}

/// Returns whether `timer` is permitted to fire on `vm`.
pub fn mayRun(timer: ScriptTimerPtr, vm: VirtualMachinePtr): bool {
    const status: ScriptExecutionStatus = @enumFromInt(unsafe { Bun__VirtualMachine__scriptExecutionStatus(vm) });
    if (status != ScriptExecutionStatus.Running) return false;
    return !unsafe { Bun__ScriptTimer__hasOutlivedItsScript(timer, vm) };
}

/// Notify the inspector that a timer was scheduled.
pub fn didSchedule(cx: JsThreadPtr, id: u64, single_shot: bool) {
    const vm = unsafe { Bun__JsThread__vm(cx) };
    if (unsafe { Bun__VirtualMachine__isInspectorEnabled(vm) }) {
        const global = unsafe { Bun__JsThread__global(cx) };
        unsafe { Bun__Debugger__didScheduleAsyncCall(global, ASYNC_CALL_TYPE_DOM_TIMER, id, single_shot); }
    }
}

/// Notify the inspector that a timer was cancelled.
pub fn didCancel(vm: VirtualMachinePtr, id: u64) {
    if (unsafe { Bun__VirtualMachine__isInspectorEnabled(vm) }) {
        const global = unsafe { Bun__VirtualMachine__global(vm) };
        unsafe { Bun__Debugger__didCancelAsyncCall(global, ASYNC_CALL_TYPE_DOM_TIMER, id); }
    }
}

/// Invoke a JS timer callback with inspector async-call notifications.
pub fn call(
    vm: VirtualMachinePtr,
    id: u64,
    this_val: JSValue,
    callback: JSValue,
    arguments: JSValue?,
    thrown: (*JSValue!)?,
): bool {
    const global = unsafe { Bun__VirtualMachine__global(vm) };
    const args_val = arguments ?? JSVALUE_UNDEFINED;
    const inspector = unsafe { Bun__VirtualMachine__isInspectorEnabled(vm) };
    if (inspector) {
        unsafe { Bun__Debugger__willDispatchAsyncCall(global, ASYNC_CALL_TYPE_DOM_TIMER, id); }
    }
    const threw = unsafe { Bun__JSTimeout__call(global, this_val, callback, args_val, thrown) };
    if (inspector) {
        unsafe { Bun__Debugger__didDispatchAsyncCall(global, ASYNC_CALL_TYPE_DOM_TIMER, id); }
    }
    return threw;
}

/// What `callback` threw, or empty (`JSVALUE_ZERO`).
pub fn callCatching(
    global: JSGlobalObject,
    callback: JSValue,
    arguments: JSValue,
): JSValue {
    let thrown: JSValue = JSVALUE_ZERO;
    * = unsafe {
        Bun__JSTimeout__call(global, JSVALUE_UNDEFINED, callback, arguments, &thrown)
    };
    return thrown;
}
