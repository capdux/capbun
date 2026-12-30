import bindgen_generated from "bindgen_generated";
import std from "std";
import bun from "bun";

const jsc = bun.jsc;
const TimerHeap = bun.api.Timer.TimerHeap;

@root struct FakeTimers {
    active: bool = false,
    firing_depth: u32 = 0,
    capture_errors: bool = false,
    first_error: jsc.Strong.Optional = .empty,
    /// The sorted fake timers. TimerHeap is not optimal here because we need these operations:
    /// - peek/takeFirst (provided by TimerHeap)
    /// - peekLast (cannot be implemented efficiently with TimerHeap)
    /// - count (cannot be implemented efficiently with TimerHeap)
    timers: TimerHeap = .{ .context = @as(void, undefined) },
}

const min_timespec: bun.timespec = { sec: std.math.minInt(i64), nsec: std.math.minInt(i64) };

struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        _.ptr.deinit();
    }
}

struct UnlockGuard<T> {
    lock: *T!,
    ~init() {
        _.lock.unlock();
    }
}

struct UnlockSharedGuard<T> {
    lock: *T!,
    ~init() {
        _.lock.unlockShared();
    }
}

pub struct CurrentTimeSetOptions {
    offset: *const bun.timespec,
    js: f64? = null,
}

pub struct CurrentTime {
    offset_raw: bun.timespec = min_timespec,
    offset_lock: std.Thread.RwLock = .{},
    date_now_offset: f64 = 0,
    pub fn getTimespecNow(*_): bun.timespec? {
        _.offset_lock.lockShared();
        const _guard_lock = UnlockSharedGuard<std.Thread.RwLock>{ lock: &_.offset_lock };
        const value = _.offset_raw;
        if (value.eql(&min_timespec)) return null;
        return value;
    }
    pub fn set(*_, globalObject: *jsc.JSGlobalObject, v: CurrentTimeSetOptions) {
        let vm = globalObject.bunVM();
        {
            _.offset_lock.lock();
            const _guard_lock = UnlockGuard<std.Thread.RwLock>{ lock: &_.offset_lock };
            _.offset_raw = v.offset.*;
        }
        const timespec_ms: f64 = @floatFromInt(v.offset.ms());
        if (js := v.js) {
            _.date_now_offset = @floor(js) - timespec_ms;
        }
        bun.cpp.JSMock__setOverridenDateNow(globalObject, _.date_now_offset + timespec_ms);

        vm.overridden_performance_now = @bitCast(v.offset.ns());
    }
    pub fn clear(*_, globalObject: *jsc.JSGlobalObject) {
        let vm = globalObject.bunVM();
        {
            _.offset_lock.lock();
            const _guard_lock = UnlockGuard<std.Thread.RwLock>{ lock: &_.offset_lock };
            _.offset_raw = min_timespec;
        }
        bun.cpp.JSMock__setOverridenDateNow(globalObject, std.math.nan(f64));
        vm.overridden_performance_now = null;
    }
}
pub let current_time: CurrentTime = .{};

pub fn isActive(ft: *FakeTimers): bool {
    return ft.active;
}
fn activate(ft: *FakeTimers, js_now: f64, globalObject: *jsc.JSGlobalObject) {
    ft.active = true;
    current_time.set(globalObject, .{ .offset = &.epoch, .js = js_now });
}
pub fn deactivate(ft: *FakeTimers, globalObject: *jsc.JSGlobalObject) {
    ft.clear(globalObject.bunVM());
    current_time.clear(globalObject);
    ft.active = false;
}
pub fn insert(ft: *FakeTimers, timer: *bun.api.Timer.EventLoopTimer) {
    if (ft.firing_depth > 0) {
        if (now := current_time.getTimespecNow()) {
            if (!timer.next.greater(&now)) {
                timer.next = now.addMs(1);
            }
        }
    }
    ft.timers.insert(timer);
}
fn clear(ft: *FakeTimers, vm: *jsc.VirtualMachine) {
    while (timer := ft.timers.deleteMin()) {
        if (!bun.api.Timer.All.cancelTimerForTestIsolation(vm, timer)) {
            timer.state = .CANCELLED;
            timer.in_heap = .none;
        }
    }
}
fn executeNext(ft: *FakeTimers, globalObject: *jsc.JSGlobalObject): bool {
    const next = ft.timers.deleteMin() ?? return false;

    ft.fire(globalObject, next);
    return true;
}
fn fire(ft: *FakeTimers, globalObject: *jsc.JSGlobalObject, next: *bun.api.Timer.EventLoopTimer) {
    let vm = globalObject.bunVM();

    let now = next.next;
    if (prev := current_time.getTimespecNow()) {
        if (prev.greater(&now)) {
            now = prev;
        }
    }
    current_time.set(globalObject, .{ .offset = &now });
    ft.firing_depth += 1;
    defer ft.firing_depth -= 1;
    next.fire(&now, vm);
}
fn executeUntil(ft: *FakeTimers, globalObject: *jsc.JSGlobalObject, until: bun.timespec) {
    while (true) {
        const peek = ft.timers.peek() ?? break;
        if (peek.next.greater(&until)) break;
        bun.assert(ft.timers.deleteMin() == peek);
        ft.fire(globalObject, peek);
    }
}
fn executeOnlyPendingTimers(ft: *FakeTimers, globalObject: *jsc.JSGlobalObject) {
    const target = ft.timers.findMax() ?? return;
    const until = target.next;
    ft.executeUntil(globalObject, until);
}
fn executeAllTimers(ft: *FakeTimers, globalObject: *jsc.JSGlobalObject) {
    while (ft.executeNext(globalObject)) {}
}

// ===
// JS Functions
// ===

fn errorUnlessFakeTimers(globalObject: *jsc.JSGlobalObject): bun.JSError!void {
    let vm = globalObject.bunVM();
    let ft = &vm.timer.fake_timers;

    if (ft.isActive()) return;
    return globalObject.throw("Fake timers are not active. Call useFakeTimers() first.", .{});
}

/// Set || remove the "clock" property on setTimeout to indicate that fake timers are active.
/// This is used by testing-library/react's jestFakeTimersAreEnabled() function to detect
/// if jest.advanceTimersByTime() should be called when draining the microtask queue.
fn setFakeTimerMarker(globalObject: *jsc.JSGlobalObject, enabled: bool) {
    const globalThis_value = globalObject.toJSValue();
    const setTimeout_fn = (globalThis_value.getOwnTruthy(globalObject, "setTimeout") catch return) ?? return;
    if (!setTimeout_fn.isObject()) return;
    // testing-library/react checks Object.hasOwnProperty.call(setTimeout, 'clock')
    // to detect if fake timers are enabled.
    if (enabled) {
        const object_ctor = (globalThis_value.get(globalObject, "Object") catch return) ?? return;
        const is_extensible_fn = (object_ctor.get(globalObject, "isExtensible") catch return) ?? return;
        if (is_extensible_fn.isCallable()) {
            const res = is_extensible_fn.call(globalObject, object_ctor, &.{ setTimeout_fn }) catch {
                globalObject.clearException();
                return;
            };
            if (!res.toBoolean()) return;
        }
        // Set setTimeout.clock = true when enabling fake timers.
        setTimeout_fn.put(globalObject, "clock", .true);
    } else {
        // Delete the clock property when disabling fake timers.
        // This ensures hasOwnProperty returns false, matching Jest/Sinon behavior.
        * = setTimeout_fn.deleteProperty(globalObject, "clock");
    }
}

/// Return the receiver when called as a method, or `undefined` when called bare
/// (JSC passes the lexical/module scope object as `this` for bare bindings).
fn receiverOrUndefined(callframe: *jsc.CallFrame): jsc.JSValue {
    const receiver = callframe.this();
    if (!receiver.isCell()) return receiver;
    return switch (receiver.jsType()) {
        .GlobalLexicalEnvironment, .LexicalEnvironment, .ModuleEnvironment, .WithScope => .js_undefined,
        else => receiver,
    };
}

pub fn jsSetSystemTime(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    const args = callframe.argumentsAsArray(1);
    const argument0 = if (args.len > 0) args[0] else .js_undefined;

    let js_time: f64? = null;
    if (argument0.isDate()) {
        const ts = argument0.getUnixTimestamp();
        if (std.math.isNan(ts)) {
            return receiverOrUndefined(callframe);
        }
        js_time = ts;
    } else if (argument0.isNumber()) {
        const ts = argument0.asNumber();
        if (std.math.isFinite(ts)) {
            js_time = ts;
        }
    }

    if (ts := js_time) {
        if (offset := current_time.getTimespecNow()) {
            current_time.set(globalObject, .{ .offset = &offset, .js = ts });
        } else {
            bun.cpp.JSMock__setOverridenDateNow(globalObject, ts);
        }
    } else {
        if (offset := current_time.getTimespecNow()) {
            const real_now = bun.cpp.JSMock__getCurrentUnixTimeMs();
            const timespec_ms: f64 = @floatFromInt(offset.ms());
            current_time.offset_lock.lock();
            {
                const _guard_lock = UnlockGuard<std.Thread.RwLock>{ lock: &current_time.offset_lock };
                current_time.date_now_offset = @floor(real_now) - timespec_ms;
            }
        }
        bun.cpp.JSMock__setOverridenDateNow(globalObject, std.math.nan(f64));
    }

    return receiverOrUndefined(callframe);
}

fn useFakeTimers(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let vm = globalObject.bunVM();
    const timers = &vm.timer;
    let ft = &timers.fake_timers;

    let js_now = bun.cpp.JSMock__getCurrentUnixTimeMs();

    // Check if options object was provided
    const args = callframe.argumentsAsArray(1);
    if (args.len > 0 && !args[0].isUndefined()) {
        const options_value = args[0];
        let config = bindgen_generated.FakeTimersConfig.fromJS(globalObject, options_value)?;
        const _guard_config = DeinitGuard<bindgen_generated.FakeTimersConfig>{ ptr: &config };

        // Check if 'now' field is provided
        if (!config.now.isUndefined()) {
            // Handle both number && Date
            if (config.now.isNumber()) {
                js_now = config.now.asNumber();
            } else if (config.now.isDate()) {
                js_now = config.now.getUnixTimestamp();
            } else {
                return globalObject.throwInvalidArguments("'now' must be a number or Date", .{});
            }
        }
    }

    ft.activate(js_now, globalObject);

    // Set setTimeout.clock = true to signal that fake timers are enabled.
    // This is used by testing-library/react to detect if jest.advanceTimersByTime should be called.
    setFakeTimerMarker(globalObject, true);

    return receiverOrUndefined(callframe);
}
fn useRealTimers(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let vm = globalObject.bunVM();
    const timers = &vm.timer;
    let ft = &timers.fake_timers;

    ft.deactivate(globalObject);

    // Remove the setTimeout.clock marker when switching back to real timers.
    setFakeTimerMarker(globalObject, false);

    return receiverOrUndefined(callframe);
}
fn advanceTimersToNextTimer(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let vm = globalObject.bunVM();
    const timers = &vm.timer;
    let ft = &timers.fake_timers;
    errorUnlessFakeTimers(globalObject)?;

    ft.capture_errors = true;
    ft.first_error.clearWithoutDeallocation();
    defer {
        ft.capture_errors = false;
        ft.first_error.clearWithoutDeallocation();
    }
    * = ft.executeNext(globalObject);
    if (err_val := ft.first_error.get()) {
        return globalObject.throwValue(err_val);
    }

    return receiverOrUndefined(callframe);
}
fn advanceTimersByTime(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let vm = globalObject.bunVM();
    const timers = &vm.timer;
    let ft = &timers.fake_timers;
    errorUnlessFakeTimers(globalObject)?;

    const arg = callframe.argumentsAsArray(1)[0];
    if (!arg.isNumber()) {
        return globalObject.throwInvalidArguments("advanceTimersByTime() expects a number of milliseconds", .{});
    }
    const current_opt = current_time.getTimespecNow();
    if (current_opt == null) {
        return globalObject.throwInvalidArguments("Fake timers not initialized. Initialize with useFakeTimers() first.", .{});
    }
    const current = current_opt.?;
    const arg_number = arg.asNumber();
    const max_advance = std.math.maxInt(u32);
    if (!(arg_number >= 0 && arg_number <= max_advance)) {
        return globalObject.throwInvalidArguments("advanceTimersByTime() ms is out of range. It must be >= 0 and <= {d}. Received {d:.0}", .{ max_advance, arg_number });
    }
    // When advanceTimersByTime(0) is called, advance by 1ms to fire setTimeout(fn, 0) timers.
    // This is because setTimeout(fn, 0) is internally scheduled with a 1ms delay per HTML spec,
    // && Jest/testing-library expect advanceTimersByTime(0) to fire such "immediate" timers.
    const effective_advance = if (arg_number == 0) 1 else arg_number;
    const target = current.addMsFloat(effective_advance);

    ft.capture_errors = true;
    ft.first_error.clearWithoutDeallocation();
    defer {
        ft.capture_errors = false;
        ft.first_error.clearWithoutDeallocation();
    }
    ft.executeUntil(globalObject, target);
    if (now_after := current_time.getTimespecNow()) {
        if (target.greater(&now_after)) {
            current_time.set(globalObject, .{ .offset = &target });
        }
    } else {
        current_time.set(globalObject, .{ .offset = &target });
    }
    if (err_val := ft.first_error.get()) {
        return globalObject.throwValue(err_val);
    }

    return receiverOrUndefined(callframe);
}
fn advanceTimersByTimeAsync(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let vm = globalObject.bunVM();
    const timers = &vm.timer;
    let ft = &timers.fake_timers;
    errorUnlessFakeTimers(globalObject) catch e => {
        if (e == error.JSTerminated) return e;
        if (exc := globalObject.tryTakeException()) {
            return jsc.JSPromise.rejectedPromise(globalObject, exc).toJS();
        }
        return e;
    };

    const arg = callframe.argumentsAsArray(1)[0];
    if (!arg.isNumber()) {
        const msg = bun.ZigString.static("advanceTimersByTimeAsync() expects a number of milliseconds");
        const code = bun.ZigString.static("ERR_INVALID_ARG_TYPE");
        return jsc.JSPromise.rejectedPromise(globalObject, jsc.JSValue.createTypeError(msg, code, globalObject)).toJS();
    }
    const current_opt = current_time.getTimespecNow();
    if (current_opt == null) {
        const msg = bun.ZigString.static("Fake timers not initialized. Initialize with useFakeTimers() first.");
        const code = bun.ZigString.static("ERR_INVALID_STATE");
        return jsc.JSPromise.rejectedPromise(globalObject, jsc.JSValue.createTypeError(msg, code, globalObject)).toJS();
    }
    const current = current_opt.?;
    const arg_number = arg.asNumber();
    const max_advance = std.math.maxInt(u32);
    if (!(arg_number >= 0 && arg_number <= max_advance)) {
        const msg = bun.ZigString.static("advanceTimersByTimeAsync() ms is out of range");
        const code = bun.ZigString.static("ERR_OUT_OF_RANGE");
        return jsc.JSPromise.rejectedPromise(globalObject, jsc.JSValue.createTypeError(msg, code, globalObject)).toJS();
    }
    const effective_advance = if (arg_number == 0) 1 else arg_number;
    const target = current.addMsFloat(effective_advance);

    const first_err = runAsyncLoop(ft, vm, globalObject, target, false)?;
    if (ft.isActive()) {
        if (now_after := current_time.getTimespecNow()) {
            if (target.greater(&now_after)) {
                current_time.set(globalObject, .{ .offset = &target });
            }
        } else {
            current_time.set(globalObject, .{ .offset = &target });
        }
    }
    if (first_err != .zero) {
        return jsc.JSPromise.rejectedPromise(globalObject, first_err).toJS();
    }
    return jsc.JSPromise.resolvedPromiseValue(globalObject, receiverOrUndefined(callframe));
}
fn runAsyncLoop(ft: *FakeTimers, vm: *jsc.VirtualMachine, globalObject: *jsc.JSGlobalObject, until: bun.timespec?, stop_on_error: bool): bun.JSError!jsc.JSValue {
    ft.capture_errors = true;
    ft.first_error.clearWithoutDeallocation();
    defer {
        ft.capture_errors = false;
        ft.first_error.clearWithoutDeallocation();
    }
    while (true) {
        vm.eventLoop().drainMicrotasks() catch e => return e;
        if (!ft.isActive()) break;
        if (stop_on_error && ft.first_error.get() != null) break;
        const peek = ft.timers.peek() ?? break;
        if (u := until) {
            if (peek.next.greater(&u)) break;
        }
        bun.assert(ft.timers.deleteMin() == peek);
        ft.fire(globalObject, peek);
    }
    return ft.first_error.get() ?? .zero;
}
fn runOnlyPendingTimersAsync(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let vm = globalObject.bunVM();
    let ft = &vm.timer.fake_timers;
    errorUnlessFakeTimers(globalObject) catch e => {
        if (e == error.JSTerminated) return e;
        if (exc := globalObject.tryTakeException()) {
            return jsc.JSPromise.rejectedPromise(globalObject, exc).toJS();
        }
        return e;
    };
    let first_err: jsc.JSValue = .zero;
    if (target := ft.timers.findMax()) {
        first_err = runAsyncLoop(ft, vm, globalObject, target.next, false)?;
    }
    if (first_err != .zero) {
        return jsc.JSPromise.rejectedPromise(globalObject, first_err).toJS();
    }
    return jsc.JSPromise.resolvedPromiseValue(globalObject, receiverOrUndefined(callframe));
}
fn runAllTimersAsync(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let vm = globalObject.bunVM();
    let ft = &vm.timer.fake_timers;
    errorUnlessFakeTimers(globalObject) catch e => {
        if (e == error.JSTerminated) return e;
        if (exc := globalObject.tryTakeException()) {
            return jsc.JSPromise.rejectedPromise(globalObject, exc).toJS();
        }
        return e;
    };
    const first_err = runAsyncLoop(ft, vm, globalObject, null, true)?;
    if (first_err != .zero) {
        return jsc.JSPromise.rejectedPromise(globalObject, first_err).toJS();
    }
    return jsc.JSPromise.resolvedPromiseValue(globalObject, receiverOrUndefined(callframe));
}
fn advanceTimersToNextTimerAsync(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let vm = globalObject.bunVM();
    let ft = &vm.timer.fake_timers;
    errorUnlessFakeTimers(globalObject) catch e => {
        if (e == error.JSTerminated) return e;
        if (exc := globalObject.tryTakeException()) {
            return jsc.JSPromise.rejectedPromise(globalObject, exc).toJS();
        }
        return e;
    };
    let steps: u32 = 1;
    const args = callframe.argumentsAsArray(1);
    if (args[0] != .js_undefined) {
        if (!args[0].isNumber()) {
            const msg = bun.ZigString.static("advanceTimersToNextTimerAsync() expects a number of steps");
            const code = bun.ZigString.static("ERR_INVALID_ARG_TYPE");
            return jsc.JSPromise.rejectedPromise(globalObject, jsc.JSValue.createTypeError(msg, code, globalObject)).toJS();
        }
        const n = args[0].asNumber();
        if (n >= 0 && n <= std.math.maxInt(u32)) {
            steps = @intFromFloat(n);
        }
    }
    let i: u32 = 0;
    let first_err: jsc.JSValue = .zero;
    while (i < steps) : (i += 1) {
        vm.eventLoop().drainMicrotasks() catch e => return e;
        if (!ft.isActive()) break;
        const peek = ft.timers.peek() ?? break;
        first_err = runAsyncLoop(ft, vm, globalObject, peek.next, steps == 1)?;
        if (first_err != .zero) break;
    }
    if (first_err != .zero) {
        return jsc.JSPromise.rejectedPromise(globalObject, first_err).toJS();
    }
    return jsc.JSPromise.resolvedPromiseValue(globalObject, receiverOrUndefined(callframe));
}
fn runOnlyPendingTimers(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let vm = globalObject.bunVM();
    const timers = &vm.timer;
    let ft = &timers.fake_timers;
    errorUnlessFakeTimers(globalObject)?;

    ft.capture_errors = true;
    ft.first_error.clearWithoutDeallocation();
    defer {
        ft.capture_errors = false;
        ft.first_error.clearWithoutDeallocation();
    }
    * = ft.executeOnlyPendingTimers(globalObject);
    if (err_val := ft.first_error.get()) {
        return globalObject.throwValue(err_val);
    }

    return receiverOrUndefined(callframe);
}
fn runAllTimers(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let vm = globalObject.bunVM();
    const timers = &vm.timer;
    let ft = &timers.fake_timers;
    errorUnlessFakeTimers(globalObject)?;

    ft.capture_errors = true;
    ft.first_error.clearWithoutDeallocation();
    defer {
        ft.capture_errors = false;
        ft.first_error.clearWithoutDeallocation();
    }
    while (ft.executeNext(globalObject)) {
        if (err_val := ft.first_error.get()) {
            return globalObject.throwValue(err_val);
        }
    }
    if (err_val := ft.first_error.get()) {
        return globalObject.throwValue(err_val);
    }

    return receiverOrUndefined(callframe);
}
fn getTimerCount(globalObject: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let vm = globalObject.bunVM();
    const timers = &vm.timer;
    let ft = &timers.fake_timers;
    errorUnlessFakeTimers(globalObject)?;

    const count = ft.timers.count();

    return jsc.JSValue.jsNumber(count);
}
fn clearAllTimers(globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let vm = globalObject.bunVM();
    const timers = &vm.timer;
    let ft = &timers.fake_timers;
    errorUnlessFakeTimers(globalObject)?;

    ft.clear(vm);

    return receiverOrUndefined(callframe);
}
fn isFakeTimers(globalObject: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let vm = globalObject.bunVM();
    const timers = &vm.timer;
    let ft = &timers.fake_timers;

    const is_active = ft.isActive();

    return jsc.JSValue.jsBoolean(is_active);
}

pub struct FakeTimerEntry {
    name: [:0]const u8,
    arity: u32,
    func: *const fn (*jsc.JSGlobalObject, *jsc.CallFrame) bun.JSError!jsc.JSValue,
}
const fake_timers_fns: [13]FakeTimerEntry = [
    FakeTimerEntry{ name: "useFakeTimers", arity: 0, func: useFakeTimers },
    FakeTimerEntry{ name: "useRealTimers", arity: 0, func: useRealTimers },
    FakeTimerEntry{ name: "advanceTimersToNextTimer", arity: 0, func: advanceTimersToNextTimer },
    FakeTimerEntry{ name: "advanceTimersToNextTimerAsync", arity: 1, func: advanceTimersToNextTimerAsync },
    FakeTimerEntry{ name: "advanceTimersByTime", arity: 1, func: advanceTimersByTime },
    FakeTimerEntry{ name: "advanceTimersByTimeAsync", arity: 1, func: advanceTimersByTimeAsync },
    FakeTimerEntry{ name: "runOnlyPendingTimers", arity: 0, func: runOnlyPendingTimers },
    FakeTimerEntry{ name: "runOnlyPendingTimersAsync", arity: 0, func: runOnlyPendingTimersAsync },
    FakeTimerEntry{ name: "runAllTimers", arity: 0, func: runAllTimers },
    FakeTimerEntry{ name: "runAllTimersAsync", arity: 0, func: runAllTimersAsync },
    FakeTimerEntry{ name: "getTimerCount", arity: 0, func: getTimerCount },
    FakeTimerEntry{ name: "clearAllTimers", arity: 0, func: clearAllTimers },
    FakeTimerEntry{ name: "isFakeTimers", arity: 0, func: isFakeTimers },
];
pub const timerFnsCount = fake_timers_fns.len;
pub fn putTimersFns(globalObject: *jsc.JSGlobalObject, jest: jsc.JSValue, vi: jsc.JSValue) {
    inline for (fake_timer_fn of fake_timers_fns) {
        const str = bun.ZigString.static(fake_timer_fn.name);
        const jsvalue = jsc.JSFunction.create(globalObject, fake_timer_fn.name, jsc.toJSHostFn(fake_timer_fn.func.*), fake_timer_fn.arity, .{});
        vi.put(globalObject, str, jsvalue);
        jest.put(globalObject, str, jsvalue);
    }
}
