// Source: bun-v1.5.0 src/runtime/node/histogram.rs | Eco: bun-only

//! The histogram classes of `node:perf_hooks`, which `createHistogram()` and `monitorEventLoopDelay()` return.

pub type RawHistogramHandle = *!?;
pub type SharedStateHandle = *!?;
pub type SharedSizeHandle = *!?;
pub type IntervalHandle = *!?;
pub type JsHeapHandle = *!?;
pub type JsScopeHandle = *!?;
pub type JSGlobalObjectHandle = *!?;
pub type JSValueHandle = u64;
pub type JSMapHandle = *!?;
pub type JSBigIntHandle = *!?;
pub type PercentilesIterHandle = *!?;

pub const MAX_SAFE_INTEGER: i64 = 9_007_199_254_740_991;
pub const I64_MAX: i64 = 9_223_372_036_854_775_807;
pub const JS_NULL: JSValueHandle = 0;

pub enum CountsKind: u8 {
    /// Only this object has them, so `record()` takes no lock.
    Own = 0,
    /// A structured clone, which can be on another thread, or a timer has them too.
    Shared = 1,
}

pub err HistogramError {
    OutOfRange,
    JsException,
}

@c pub struct Timespec {
    sec: i64,
    nsec: i64,
}

@c pub struct SampleResult {
    now: Timespec,
    grown: usize,
}

@c pub struct HistogramJSON {
    count: u64,
    min: u64,
    max: u64,
    mean: f64,
    exceeds: u64,
    stddev: f64,
    percentiles: JSValueHandle,
}

@c pub struct PercentileEntry {
    has_more: bool,
    percentile: f64,
    value: u64,
}

@c pub struct ValidateIntResult {
    ok: bool,
    value: i64,
}

pub @c {
    /// `Timespec::now` has whole microseconds on macOS.
    fn uv_hrtime(): u64;

    fn Bun__Timespec__nowForceRealTime(): Timespec;
    fn Bun__Timespec__ns(ts: Timespec): u64;

    fn Bun__HdrHistogram__new(lowest: u64, highest: u64, figures: u32): RawHistogramHandle;
    fn Bun__HdrHistogram__destroy(h: RawHistogramHandle);
    fn Bun__HdrHistogram__clone(h: RawHistogramHandle): RawHistogramHandle;
    fn Bun__HdrHistogram__record(h: RawHistogramHandle, value: u64);
    fn Bun__HdrHistogram__add(dst: RawHistogramHandle, src: RawHistogramHandle);
    fn Bun__HdrHistogram__reset(h: RawHistogramHandle);
    fn Bun__HdrHistogram__memorySize(h: RawHistogramHandle): usize;
    fn Bun__HdrHistogram__count(h: RawHistogramHandle): u64;
    fn Bun__HdrHistogram__min(h: RawHistogramHandle): u64;
    fn Bun__HdrHistogram__max(h: RawHistogramHandle): u64;
    fn Bun__HdrHistogram__mean(h: RawHistogramHandle): f64;
    fn Bun__HdrHistogram__exceeds(h: RawHistogramHandle): u64;
    fn Bun__HdrHistogram__stddev(h: RawHistogramHandle): f64;
    fn Bun__HdrHistogram__valueAtPercentile(h: RawHistogramHandle, percentile: f64): u64;
    fn Bun__HdrHistogram__percentilesIterNew(h: RawHistogramHandle): PercentilesIterHandle;
    fn Bun__HdrHistogram__percentilesIterNext(it: PercentilesIterHandle): PercentileEntry;
    fn Bun__HdrHistogram__percentilesIterDestroy(it: PercentilesIterHandle);

    fn Bun__HistSize__new(initial: usize): SharedSizeHandle;
    fn Bun__HistSize__clone(size: SharedSizeHandle): SharedSizeHandle;
    fn Bun__HistSize__release(size: SharedSizeHandle);
    fn Bun__HistSize__loadRelaxed(size: SharedSizeHandle): usize;
    fn Bun__HistSize__update(size: SharedSizeHandle, new_size: usize): usize;

    fn Bun__HistSharedState__new(h: RawHistogramHandle, previous_ns: u64): SharedStateHandle;
    fn Bun__HistSharedState__clone(s: SharedStateHandle): SharedStateHandle;
    fn Bun__HistSharedState__release(s: SharedStateHandle);
    fn Bun__HistSharedState__addr(s: SharedStateHandle): usize;
    fn Bun__HistSharedState__lock(s: SharedStateHandle): *State!;
    fn Bun__HistSharedState__unlock(s: SharedStateHandle);

    fn Bun__HistInterval__new(state: SharedStateHandle, size: SharedSizeHandle, resolution_ms: u32): IntervalHandle;
    fn Bun__HistInterval__release(interval: IntervalHandle);
    fn Bun__HistInterval__enable(interval: IntervalHandle);
    fn Bun__HistInterval__disable(interval: IntervalHandle);

    fn Bun__Hist__scopeGlobal(cx: JsScopeHandle): JSGlobalObjectHandle;
    fn Bun__Hist__scopeHeap(cx: JsScopeHandle): JsHeapHandle;
    fn Bun__Hist__reportExtraMemory(heap: JsHeapHandle, this_val: JSValueHandle, grown: usize);
    fn Bun__Hist__createRecordableWrapper(heap: JsHeapHandle, hist: *Histogram!): JSValueHandle;
    fn Bun__Hist__createELDWrapper(heap: JsHeapHandle, hist: *Histogram!): JSValueHandle;
    fn Bun__Hist__createBaseWrapper(heap: JsHeapHandle, hist: *Histogram!): JSValueHandle;
    fn Bun__Hist__isHistogram(val: JSValueHandle): bool;
    fn Bun__Hist__isRecordableWrapper(val: JSValueHandle): bool;

    fn Bun__Hist__jsMapCreate(global: JSGlobalObjectHandle): JSValueHandle;
    fn Bun__Hist__jsMapFromJs(val: JSValueHandle): JSMapHandle;
    fn Bun__Hist__jsMapSet(map: JSMapHandle, global: JSGlobalObjectHandle, key: JSValueHandle, val: JSValueHandle): bool;
    fn Bun__Hist__jsNumber(val: f64): JSValueHandle;
    fn Bun__Hist__jsNumberFromU64(val: u64): JSValueHandle;
    fn Bun__Hist__jsFromU64NoTruncate(global: JSGlobalObjectHandle, val: u64): JSValueHandle;
    fn Bun__Hist__jsValueIsNumber(val: JSValueHandle): bool;
    fn Bun__Hist__jsBigIntFromJs(val: JSValueHandle): JSBigIntHandle;
    fn Bun__Hist__jsBigIntInInt64Range(val: JSValueHandle, min_val: i64, max_val: i64): bool;
    fn Bun__Hist__jsBigIntToInt64(bi: JSBigIntHandle): i64;
    fn Bun__Hist__validateInteger(global: JSGlobalObjectHandle, val: JSValueHandle, min_val: i64, max_val: i64): ValidateIntResult;
    fn Bun__Hist__throwOutOfRangePercentile(heap: JsHeapHandle, percentile: f64);
    fn Bun__Hist__throwOutOfRangeValue(heap: JsHeapHandle);
    fn Bun__Hist__percentilesToRecord(heap: JsHeapHandle, it: PercentilesIterHandle): JSValueHandle;
}

/// Core mutable state protected either by single-owner access or `SharedStateHandle` mutex.
@c pub struct State {
    histogram: RawHistogramHandle,
    /// When `recordDelta` last ran, or 0.
    previous_ns: u64,
}

fn stateRecordDelta(state: *State!, now_ns: u64) {
    unsafe {
        if (state.previous_ns > 0) {
            const delta: u64 = now_ns -| state.previous_ns;
            Bun__HdrHistogram__record(state.histogram, delta);
        }
        state.previous_ns = now_ns;
    }
}

fn stateAdd(dst: *State!, src: *const State!) {
    unsafe {
        Bun__HdrHistogram__add(dst.histogram, src.histogram);
        if (src.previous_ns > dst.previous_ns) {
            dst.previous_ns = src.previous_ns;
        }
    }
}

fn stateAddToItself(state: *State!) {
    const copy = unsafe { Bun__HdrHistogram__clone(state.histogram) };
    if (copy != null) {
        unsafe {
            Bun__HdrHistogram__add(state.histogram, copy);
            Bun__HdrHistogram__destroy(copy);
        }
    }
}

fn sizeUpdateFromState(size: SharedSizeHandle, state: *const State!): usize {
    const mem = unsafe { Bun__HdrHistogram__memorySize(state.histogram) };
    return unsafe { Bun__HistSize__update(size, mem) };
}

/// RAII iterator guard for percentiles enumeration.
struct PercentilesIterGuard {
    handle: PercentilesIterHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__HdrHistogram__percentilesIterDestroy(h); }
        }
    }
}

/// RAII lock guard for `SharedStateHandle`.
struct SharedStateLock {
    shared: SharedStateHandle = null,
    state: (*State!)? = null,

    static fn acquire(shared: SharedStateHandle): SharedStateLock {
        return SharedStateLock{
            shared: shared,
            state: unsafe { Bun__HistSharedState__lock(shared) },
        };
    }

    ~init() {
        if (_.shared != null) {
            const s = _.shared;
            _.shared = null;
            _.state = null;
            unsafe { Bun__HistSharedState__unlock(s); }
        }
    }
}

/// An `ELDHistogram`, as the timer that samples the event loop sees it.
pub struct Interval {
    state: SharedStateHandle = null,
    size: SharedSizeHandle = null,
    /// Never 0.
    resolution_ms: u32 = 1,

    /// Returns the time of the sample, and the bytes that the counts have grown by.
    fn sample(): SampleResult {
        const now = unsafe { Bun__Timespec__nowForceRealTime() };
        const now_ns = unsafe { Bun__Timespec__ns(now) };
        const guard = SharedStateLock.acquire(_.state);
        let grown: usize = 0;
        if (st := guard.state) {
            stateRecordDelta(st, now_ns);
            grown = sizeUpdateFromState(_.size, st);
        }
        return SampleResult{ now: now, grown: grown };
    }

    ~init() {
        if (_.state != null) {
            const s = _.state;
            _.state = null;
            unsafe { Bun__HistSharedState__release(s); }
        }
        if (_.size != null) {
            const sz = _.size;
            _.size = null;
            unsafe { Bun__HistSize__release(sz); }
        }
    }
}

/// The GC is told what JavaScriptCore tells it of a `SharedArrayBuffer`.
pub struct Histogram {
    counts_kind: CountsKind = .Own,
    own_state: State = State{ histogram: null, previous_ns: 0 },
    shared_state: SharedStateHandle = null,
    size: SharedSizeHandle = null,
    interval: IntervalHandle = null,
    interval_enabled: bool = false,

    fn estimatedSize(): usize {
        return unsafe { Bun__HistSize__loadRelaxed(_.size) };
    }

    static fn reportGrowth(heap: JsHeapHandle, this_value: JSValueHandle, grown: usize) {
        if (grown > 0) {
            unsafe { Bun__Hist__reportExtraMemory(heap, this_value, grown); }
        }
    }

    fn share(*_): SharedStateHandle {
        if (_.counts_kind == .Shared) {
            return unsafe { Bun__HistSharedState__clone(_.shared_state) };
        }
        const raw = _.own_state.histogram;
        const prev = _.own_state.previous_ns;
        _.own_state.histogram = null;
        _.own_state.previous_ns = 0;
        const shared = unsafe { Bun__HistSharedState__new(raw, prev) };
        _.shared_state = unsafe { Bun__HistSharedState__clone(shared) };
        _.counts_kind = .Shared;
        return shared;
    }

    fn getCount(): u64 {
        if (_.counts_kind == .Own) {
            return unsafe { Bun__HdrHistogram__count(_.own_state.histogram) };
        }
        const guard = SharedStateLock.acquire(_.shared_state);
        if (st := guard.state) {
            return unsafe { Bun__HdrHistogram__count(st.histogram) };
        }
        return 0;
    }

    fn getMin(): u64 {
        if (_.counts_kind == .Own) {
            return unsafe { Bun__HdrHistogram__min(_.own_state.histogram) };
        }
        const guard = SharedStateLock.acquire(_.shared_state);
        if (st := guard.state) {
            return unsafe { Bun__HdrHistogram__min(st.histogram) };
        }
        return 0;
    }

    fn getMax(): u64 {
        if (_.counts_kind == .Own) {
            return unsafe { Bun__HdrHistogram__max(_.own_state.histogram) };
        }
        const guard = SharedStateLock.acquire(_.shared_state);
        if (st := guard.state) {
            return unsafe { Bun__HdrHistogram__max(st.histogram) };
        }
        return 0;
    }

    fn getMean(): f64 {
        if (_.counts_kind == .Own) {
            return unsafe { Bun__HdrHistogram__mean(_.own_state.histogram) };
        }
        const guard = SharedStateLock.acquire(_.shared_state);
        if (st := guard.state) {
            return unsafe { Bun__HdrHistogram__mean(st.histogram) };
        }
        return 0.0;
    }

    fn getExceeds(): u64 {
        if (_.counts_kind == .Own) {
            return unsafe { Bun__HdrHistogram__exceeds(_.own_state.histogram) };
        }
        const guard = SharedStateLock.acquire(_.shared_state);
        if (st := guard.state) {
            return unsafe { Bun__HdrHistogram__exceeds(st.histogram) };
        }
        return 0;
    }

    fn getStddev(): f64 {
        if (_.counts_kind == .Own) {
            return unsafe { Bun__HdrHistogram__stddev(_.own_state.histogram) };
        }
        const guard = SharedStateLock.acquire(_.shared_state);
        if (st := guard.state) {
            return unsafe { Bun__HdrHistogram__stddev(st.histogram) };
        }
        return 0.0;
    }

    fn snapshotPercentiles(): PercentilesIterGuard {
        if (_.counts_kind == .Own) {
            return PercentilesIterGuard{
                handle: unsafe { Bun__HdrHistogram__percentilesIterNew(_.own_state.histogram) },
            };
        }
        const guard = SharedStateLock.acquire(_.shared_state);
        if (st := guard.state) {
            return PercentilesIterGuard{
                handle: unsafe { Bun__HdrHistogram__percentilesIterNew(st.histogram) },
            };
        }
        return PercentilesIterGuard{ handle: null };
    }

    fn percentilesMap(cx: JsScopeHandle, as_bigint: bool): JSValueHandle! {
        const it = _.snapshotPercentiles();
        const global = unsafe { Bun__Hist__scopeGlobal(cx) };
        const value = unsafe { Bun__Hist__jsMapCreate(global) };
        const map = unsafe { Bun__Hist__jsMapFromJs(value) };
        if (map != null && it.handle != null) {
            while (true) {
                const entry = unsafe { Bun__HdrHistogram__percentilesIterNext(it.handle) };
                if (!entry.has_more) break;
                const key = unsafe { Bun__Hist__jsNumber(entry.percentile) };
                const js_val = if (as_bigint)
                    unsafe { Bun__Hist__jsFromU64NoTruncate(global, entry.value) }
                else
                    unsafe { Bun__Hist__jsNumberFromU64(entry.value) };
                if (!unsafe { Bun__Hist__jsMapSet(map, global, key, js_val) }) {
                    return error.JsException;
                }
            }
        }
        return value;
    }

    fn getPercentiles(cx: JsScopeHandle): JSValueHandle! {
        return _.percentilesMap(cx, false);
    }

    fn getPercentilesBigInt(cx: JsScopeHandle): JSValueHandle! {
        return _.percentilesMap(cx, true);
    }

    fn percentile(heap: JsHeapHandle, pct: f64): u64! {
        if (!(pct > 0.0 && pct <= 100.0)) {
            unsafe { Bun__Hist__throwOutOfRangePercentile(heap, pct); }
            return error.OutOfRange;
        }
        if (_.counts_kind == .Own) {
            return unsafe { Bun__HdrHistogram__valueAtPercentile(_.own_state.histogram, pct) };
        }
        const guard = SharedStateLock.acquire(_.shared_state);
        if (st := guard.state) {
            return unsafe { Bun__HdrHistogram__valueAtPercentile(st.histogram, pct) };
        }
        return 0;
    }

    fn reset(*_) {
        if (_.counts_kind == .Own) {
            unsafe { Bun__HdrHistogram__reset(_.own_state.histogram); }
            _.own_state.previous_ns = 0;
            * = sizeUpdateFromState(_.size, unsafe { &_.own_state });
            return;
        }
        const guard = SharedStateLock.acquire(_.shared_state);
        if (st := guard.state) {
            unsafe {
                Bun__HdrHistogram__reset(st.histogram);
                st.previous_ns = 0;
            }
            * = sizeUpdateFromState(_.size, st);
        }
    }

    fn toJson(heap: JsHeapHandle): HistogramJSON! {
        let json = HistogramJSON{
            count: 0,
            min: 0,
            max: 0,
            mean: 0.0,
            exceeds: 0,
            stddev: 0.0,
            percentiles: JS_NULL,
        };
        let it = PercentilesIterGuard{ handle: null };
        if (_.counts_kind == .Own) {
            const h = _.own_state.histogram;
            json.count = unsafe { Bun__HdrHistogram__count(h) };
            json.min = unsafe { Bun__HdrHistogram__min(h) };
            json.max = unsafe { Bun__HdrHistogram__max(h) };
            json.mean = unsafe { Bun__HdrHistogram__mean(h) };
            json.exceeds = unsafe { Bun__HdrHistogram__exceeds(h) };
            json.stddev = unsafe { Bun__HdrHistogram__stddev(h) };
            it = PercentilesIterGuard{ handle: unsafe { Bun__HdrHistogram__percentilesIterNew(h) } };
        } else {
            const guard = SharedStateLock.acquire(_.shared_state);
            if (st := guard.state) {
                const h = unsafe { st.histogram };
                json.count = unsafe { Bun__HdrHistogram__count(h) };
                json.min = unsafe { Bun__HdrHistogram__min(h) };
                json.max = unsafe { Bun__HdrHistogram__max(h) };
                json.mean = unsafe { Bun__HdrHistogram__mean(h) };
                json.exceeds = unsafe { Bun__HdrHistogram__exceeds(h) };
                json.stddev = unsafe { Bun__HdrHistogram__stddev(h) };
                it = PercentilesIterGuard{ handle: unsafe { Bun__HdrHistogram__percentilesIterNew(h) } };
            }
        }
        json.percentiles = unsafe { Bun__Hist__percentilesToRecord(heap, it.handle) };
        if (json.percentiles == JS_NULL) return error.JsException;
        return json;
    }

    fn record(*_, this_value: JSValueHandle, cx: JsScopeHandle, val: JSValueHandle)! {
        const global = unsafe { Bun__Hist__scopeGlobal(cx) };
        const heap = unsafe { Bun__Hist__scopeHeap(cx) };
        let value: u64 = 0;
        const is_num = unsafe { Bun__Hist__jsValueIsNumber(val) };
        const big_int = if (is_num) null else unsafe { Bun__Hist__jsBigIntFromJs(val) };
        if (big_int != null) {
            if (!unsafe { Bun__Hist__jsBigIntInInt64Range(val, 1, I64_MAX) }) {
                unsafe { Bun__Hist__throwOutOfRangeValue(heap); }
                return error.OutOfRange;
            }
            value = u64(unsafe { Bun__Hist__jsBigIntToInt64(big_int) });
        } else {
            const vres = unsafe { Bun__Hist__validateInteger(global, val, 1, MAX_SAFE_INTEGER) };
            if (!vres.ok) return error.JsException;
            value = u64(vres.value);
        }

        let grown: usize = 0;
        if (_.counts_kind == .Own) {
            unsafe { Bun__HdrHistogram__record(_.own_state.histogram, value); }
            grown = sizeUpdateFromState(_.size, unsafe { &_.own_state });
        } else {
            const guard = SharedStateLock.acquire(_.shared_state);
            if (st := guard.state) {
                unsafe { Bun__HdrHistogram__record(st.histogram, value); }
                grown = sizeUpdateFromState(_.size, st);
            }
        }
        Histogram.reportGrowth(heap, this_value, grown);
    }

    fn recordDelta(*_, this_value: JSValueHandle, heap: JsHeapHandle) {
        const now_ns = unsafe { uv_hrtime() };
        let grown: usize = 0;
        if (_.counts_kind == .Own) {
            stateRecordDelta(unsafe { &_.own_state }, now_ns);
            grown = sizeUpdateFromState(_.size, unsafe { &_.own_state });
        } else {
            const guard = SharedStateLock.acquire(_.shared_state);
            if (st := guard.state) {
                stateRecordDelta(st, now_ns);
                grown = sizeUpdateFromState(_.size, st);
            }
        }
        Histogram.reportGrowth(heap, this_value, grown);
    }

    fn add(*_, this_value: JSValueHandle, heap: JsHeapHandle, other: *const Histogram!) {
        let grown: usize = 0;
        const same_obj = unsafe { @intFromPtr(_) == @intFromPtr(other) };
        if (same_obj) {
            if (_.counts_kind == .Own) {
                stateAddToItself(unsafe { &_.own_state });
                grown = sizeUpdateFromState(_.size, unsafe { &_.own_state });
            } else {
                const guard = SharedStateLock.acquire(_.shared_state);
                if (st := guard.state) {
                    stateAddToItself(st);
                    grown = sizeUpdateFromState(_.size, st);
                }
            }
        } else if (_.counts_kind == .Own && unsafe { other.counts_kind } == .Own) {
            stateAdd(unsafe { &_.own_state }, unsafe { &other.own_state });
            grown = sizeUpdateFromState(_.size, unsafe { &_.own_state });
        } else if (_.counts_kind == .Own && unsafe { other.counts_kind } == .Shared) {
            const o_guard = SharedStateLock.acquire(unsafe { other.shared_state });
            if (ost := o_guard.state) {
                stateAdd(unsafe { &_.own_state }, ost);
                grown = sizeUpdateFromState(_.size, unsafe { &_.own_state });
            }
        } else if (_.counts_kind == .Shared && unsafe { other.counts_kind } == .Own) {
            const t_guard = SharedStateLock.acquire(_.shared_state);
            if (tst := t_guard.state) {
                stateAdd(tst, unsafe { &other.own_state });
                grown = sizeUpdateFromState(_.size, tst);
            }
        } else {
            const a_addr = unsafe { Bun__HistSharedState__addr(_.shared_state) };
            const b_addr = unsafe { Bun__HistSharedState__addr(other.shared_state) };
            if (a_addr == b_addr) {
                const guard = SharedStateLock.acquire(_.shared_state);
                if (st := guard.state) {
                    stateAddToItself(st);
                    grown = sizeUpdateFromState(_.size, st);
                }
            } else if (a_addr < b_addr) {
                // Lock in address order to avoid deadlock with concurrent reverse `add`.
                const t_guard = SharedStateLock.acquire(_.shared_state);
                const o_guard = SharedStateLock.acquire(unsafe { other.shared_state });
                if (tst := t_guard.state) {
                    if (ost := o_guard.state) {
                        stateAdd(tst, ost);
                        grown = sizeUpdateFromState(_.size, tst);
                    }
                }
            } else {
                const o_guard = SharedStateLock.acquire(unsafe { other.shared_state });
                const t_guard = SharedStateLock.acquire(_.shared_state);
                if (tst := t_guard.state) {
                    if (ost := o_guard.state) {
                        stateAdd(tst, ost);
                        grown = sizeUpdateFromState(_.size, tst);
                    }
                }
            }
        }
        Histogram.reportGrowth(heap, this_value, grown);
    }

    fn setEnabled(*_, should_enable: bool): bool {
        if (_.interval == null) return false;
        if (_.interval_enabled == should_enable) return false;
        _.interval_enabled = should_enable;
        if (should_enable) {
            // The time it was disabled for is not a delay of the event loop.
            if (_.counts_kind == .Own) {
                _.own_state.previous_ns = 0;
            } else {
                const guard = SharedStateLock.acquire(_.shared_state);
                if (st := guard.state) {
                    unsafe { st.previous_ns = 0; }
                }
            }
            unsafe { Bun__HistInterval__enable(_.interval); }
        } else {
            unsafe { Bun__HistInterval__disable(_.interval); }
        }
        return true;
    }

    fn enable(*_): bool {
        return _.setEnabled(true);
    }

    fn disable(*_): bool {
        return _.setEnabled(false);
    }

    ~init() {
        if (_.interval != null) {
            const iv = _.interval;
            _.interval = null;
            unsafe { Bun__HistInterval__release(iv); }
        }
        if (_.counts_kind == .Own && _.own_state.histogram != null) {
            const h = _.own_state.histogram;
            _.own_state.histogram = null;
            unsafe { Bun__HdrHistogram__destroy(h); }
        }
        if (_.shared_state != null) {
            const s = _.shared_state;
            _.shared_state = null;
            unsafe { Bun__HistSharedState__release(s); }
        }
        if (_.size != null) {
            const sz = _.size;
            _.size = null;
            unsafe { Bun__HistSize__release(sz); }
        }
    }
}

pub fn createRecordable(heap: JsHeapHandle, lowest: u64, highest: u64, figures: u32): JSValueHandle? {
    const raw = unsafe { Bun__HdrHistogram__new(lowest, highest, figures) };
    if (raw == null) return null;
    const mem = unsafe { Bun__HdrHistogram__memorySize(raw) };
    let hist = Histogram{
        counts_kind: .Own,
        own_state: State{ histogram: raw, previous_ns: 0 },
        shared_state: null,
        size: unsafe { Bun__HistSize__new(mem) },
        interval: null,
        interval_enabled: false,
    };
    const wrapper = unsafe { Bun__Hist__createRecordableWrapper(heap, &hist) };
    hist.own_state.histogram = null;
    hist.size = null;
    return wrapper;
}

pub fn createInterval(heap: JsHeapHandle, resolution: f64): JSValueHandle {
    const raw = unsafe { Bun__HdrHistogram__new(1000, u64(I64_MAX), 3) };
    const mem = unsafe { Bun__HdrHistogram__memorySize(raw) };
    const size = unsafe { Bun__HistSize__new(mem) };
    const state = unsafe { Bun__HistSharedState__new(raw, 0) };
    let res_ms: u32 = 1;
    if (resolution >= 4294967295.0) {
        res_ms = 0xFFFF_FFFF;
    } else if (resolution >= 1.0) {
        res_ms = @as(u32, @intFromFloat(resolution));
    }
    const interval = unsafe {
        Bun__HistInterval__new(
            Bun__HistSharedState__clone(state),
            Bun__HistSize__clone(size),
            res_ms,
        )
    };
    let hist = Histogram{
        counts_kind: .Shared,
        own_state: State{ histogram: null, previous_ns: 0 },
        shared_state: state,
        size: size,
        interval: interval,
        interval_enabled: false,
    };
    const wrapper = unsafe { Bun__Hist__createELDWrapper(heap, &hist) };
    hist.shared_state = null;
    hist.size = null;
    hist.interval = null;
    return wrapper;
}

pub fn isHistogram(value: JSValueHandle): bool {
    return unsafe { Bun__Hist__isHistogram(value) };
}

/// What a structured clone message has of a histogram.
pub struct Shared {
    state: SharedStateHandle = null,
    size: SharedSizeHandle = null,
    recordable: bool = false,

    static fn create(histogram: *Histogram, wrapper: JSValueHandle): Shared {
        return Shared{
            state: histogram.share(),
            size: unsafe { Bun__HistSize__clone(histogram.size) },
            recordable: unsafe { Bun__Hist__isRecordableWrapper(wrapper) },
        };
    }

    fn toJs(heap: JsHeapHandle): JSValueHandle {
        let hist = Histogram{
            counts_kind: .Shared,
            own_state: State{ histogram: null, previous_ns: 0 },
            shared_state: unsafe { Bun__HistSharedState__clone(_.state) },
            size: unsafe { Bun__HistSize__clone(_.size) },
            interval: null,
            interval_enabled: false,
        };
        const out = if (_.recordable)
            unsafe { Bun__Hist__createRecordableWrapper(heap, &hist) }
        else
            unsafe { Bun__Hist__createBaseWrapper(heap, &hist) };
        hist.shared_state = null;
        hist.size = null;
        return out;
    }

    ~init() {
        if (_.state != null) {
            const s = _.state;
            _.state = null;
            unsafe { Bun__HistSharedState__release(s); }
        }
        if (_.size != null) {
            const sz = _.size;
            _.size = null;
            unsafe { Bun__HistSize__release(sz); }
        }
    }
}
