// Source: bun-v1.5.0 src/sema/util/helpers.rs | Eco: standalone
//! Idle threads for a step that is too far down the stack to be handed them as an argument.

import builtin from "builtin";

pub const WorkFn = *const fn (*!?, usize);
pub const InParallelFn = *const fn (*!?, usize, WorkCallback);

pub struct WorkCallback {
    ctx: *!? = null,
    call_fn: WorkFn,

    fn call(index: usize) {
        _.call_fn(_.ctx, index);
    }
}

/// `in_parallel(n, f)` calls `f(i)` once for every `i < n`, on any number of threads, and returns after the last call.
pub struct InParallel {
    ctx: *!? = null,
    call_fn: InParallelFn,

    static fn sequential(): InParallel {
        return InParallel{
            ctx: null,
            call_fn: sequentialInParallel,
        };
    }

    fn call(count: usize, work: WorkCallback) {
        _.call_fn(_.ctx, count, work);
    }
}

fn sequentialInParallel(ctx: *!?, count: usize, work: WorkCallback) {
    * = ctx;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        work.call(i);
    }
}

@tls let lent_helpers: InParallel? = null;

/// RAII guard restoring the previous thread-local `InParallel` dispatcher on scope exit.
struct HelperRestore {
    prev: InParallel?,

    ~init() {
        lent_helpers = _.prev;
    }
}

/// `withHelpers` on this thread gets `in_parallel` until `then_fn` returns.
pub fn lendHelpers(
    comptime R: type,
    in_parallel: InParallel,
    ctx: *!?,
    then_fn: *const fn (*!?) R,
): R {
    const prev = lent_helpers;
    lent_helpers = in_parallel;
    const restore = HelperRestore{ prev: prev };
    * = restore;
    return then_fn(ctx);
}

/// Void-returning variant of `lendHelpers`.
pub fn lendHelpersVoid(
    in_parallel: InParallel,
    ctx: *!?,
    then_fn: *const fn (*!?),
) {
    const prev = lent_helpers;
    lent_helpers = in_parallel;
    const restore = HelperRestore{ prev: prev };
    * = restore;
    then_fn(ctx);
}

pub fn hasHelpers(): bool {
    return lent_helpers != null;
}

pub fn withHelpers(
    comptime R: type,
    ctx: *!?,
    then_fn: *const fn (*!?, InParallel) R,
): R {
    if (lent := lent_helpers) {
        return then_fn(ctx, lent);
    }
    return then_fn(ctx, InParallel.sequential());
}

pub fn withHelpersVoid(
    ctx: *!?,
    then_fn: *const fn (*!?, InParallel),
) {
    if (lent := lent_helpers) {
        then_fn(ctx, lent);
        return;
    }
    then_fn(ctx, InParallel.sequential());
}

const PREFAULT_AT_A_TIME: usize = 128 << 10;
const PAGE_SIZE: usize = 4096;

fn prefaultByteRange(ptr: [*]u8!, start: usize, len: usize) {
    let offset: usize = 0;
    while (offset < len) : (offset += PAGE_SIZE) {
        unsafe {
            ptr[start + offset] = 0;
        }
    }
    if (len > 0) {
        unsafe {
            ptr[start + len - 1] = 0;
        }
    }
}

struct PrefaultContext {
    base: [*]u8!,
    total_len: usize,
    chunk_bytes: usize,
    chunk_count: usize,
}

fn prefaultPartWork(raw_ctx: *!?, index: usize) {
    const ctx_ptr = unsafe { @as(*const PrefaultContext, @ptrCast(raw_ctx.?)) };
    const start = index * ctx_ptr.chunk_bytes;
    if (start >= ctx_ptr.total_len) return;
    const rem = ctx_ptr.total_len - start;
    const chunk_len = if (rem < ctx_ptr.chunk_bytes) rem else ctx_ptr.chunk_bytes;
    prefaultByteRange(ctx_ptr.base, start, chunk_len);
}

fn prefaultDispatch(raw_ctx: *!?, in_parallel: InParallel) {
    const ctx_ptr = unsafe { @as(*const PrefaultContext, @ptrCast(raw_ctx.?)) };
    in_parallel.call(ctx_ptr.chunk_count, WorkCallback{
        ctx: raw_ctx,
        call_fn: prefaultPartWork,
    });
}

/// Prefaults pages of `room` across helper threads on Linux when `room.len >= 4 * 128 KiB`.
pub fn prefaultBytes(room: []u8) {
    if (room.len < 4 * PREFAULT_AT_A_TIME || builtin.os.tag != .linux) {
        prefaultByteRange(room.ptr, 0, room.len);
        return;
    }
    const chunk_count = (room.len + PREFAULT_AT_A_TIME - 1) / PREFAULT_AT_A_TIME;
    let ctx = PrefaultContext{
        base: room.ptr,
        total_len: room.len,
        chunk_bytes: PREFAULT_AT_A_TIME,
        chunk_count: chunk_count,
    };
    const raw_ctx: *!? = unsafe { @as(*!?, @ptrCast(&ctx)) };
    withHelpersVoid(raw_ctx, prefaultDispatch);
}
