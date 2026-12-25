// Source: bun-v1.5.0 src/runtime/cli/short_run.rs | Eco: decouple

//! For `bun check`, `bun lint` and `bun fmt`, which start many threads and end soon.

pub const M_ARENA_MAX: i32 = -8;

pub @c {
    fn Bun__threading__mutexSpinBeforeSleeping();
    fn mallopt(param: i32, value: i32): i32;
}

/// Tunes mutex spin behavior and caps glibc arena count for short-lived multi-threaded CLI runs.
pub fn expectManyThreads() {
    unsafe { Bun__threading__mutexSpinBeforeSleeping(); }
    shareHeapsOfLibc();
}

/// Caps glibc per-thread arenas to avoid page-fault stalls when mimalloc is the primary allocator.
pub fn shareHeapsOfLibc() {
    if (@import("builtin").os.tag == .linux && @import("builtin").abi.isGnu()) {
        * = unsafe { mallopt(M_ARENA_MAX, 4) };
    }
}
