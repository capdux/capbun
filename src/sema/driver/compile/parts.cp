// Source: bun-v1.5.0 src/sema/driver/compile/parts.rs | Eco: standalone
//! Work-splitting callbacks passed into parallel checking/visiting stages.

pub const WorkFn = *const fn (*!?, usize);
pub const InParallelFn = *const fn (*!?, usize, WorkCallback);
pub const CheckerAskFn = *const fn (*!?, *!?, usize);
pub const MeanwhileFn = *const fn (*!?);
pub const RunPartsFn = *const fn (*!?, usize, CheckerAsk, *Meanwhile) bool;

/// Type-erased `&(dyn Fn(usize) + Sync)` work unit.
pub struct WorkCallback {
    ctx: *!? = null,
    call_fn: WorkFn,

    fn call(index: usize) {
        _.call_fn(_.ctx, index);
    }
}

/// Type-erased `&(dyn Fn(usize, &(dyn Fn(usize) + Sync)) + Sync)` parallel dispatcher.
pub struct InParallel {
    ctx: *!? = null,
    call_fn: InParallelFn,

    fn call(count: usize, work: WorkCallback) {
        _.call_fn(_.ctx, count, work);
    }
}

/// Type-erased `&(dyn Fn(&mut Checker<'_, 's>, usize) + Sync)` per-part checker callback.
pub struct CheckerAsk {
    ctx: *!? = null,
    call_fn: CheckerAskFn,

    fn call(checker: *!?, index: usize) {
        _.call_fn(_.ctx, checker, index);
    }
}

/// Type-erased `&mut dyn FnMut()` callback executed on the coordinating thread while workers run.
pub struct Meanwhile {
    ctx: *!? = null,
    call_fn: MeanwhileFn,

    fn call(*_) {
        _.call_fn(_.ctx);
    }
}

/// Type-erased `RunParts<'r, 's>` runner.
pub struct RunParts {
    ctx: *!? = null,
    call_fn: RunPartsFn,

    fn call(count: usize, ask: CheckerAsk, meanwhile: *Meanwhile): bool {
        return _.call_fn(_.ctx, count, ask, meanwhile);
    }
}

/// Coordinates splitting a visit across helper threads and a meanwhile callback.
pub struct PartsOfVisit {
    run_parts: RunParts,
    in_parallel_runner: InParallel,

    fn inParallel(): InParallel {
        return _.in_parallel_runner;
    }

    fn run(count: usize, ask: CheckerAsk, meanwhile: *Meanwhile): bool {
        return _.run_parts.call(count, ask, meanwhile);
    }
}
