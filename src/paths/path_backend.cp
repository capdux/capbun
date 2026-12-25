// Source: bun-v1.5.0 src/paths/path_backend.rs
//! Where a path stores its units.

import std from "std";
import bun from "bun";
import * as path_unit from "./path_unit.cp";

/// The result does not fit a fixed-size buffer. The path is unchanged.
pub err PathBackendError {
    NameTooLong,
}

/// Passed by value to out-of-line helpers, so that a path can stay in registers.
struct RawBuf<U> {
    ptr: [*]U!,
    capacity: usize,

    /// Leaves room for what is pushed later.
    static fn withRoomFor(capacity: usize): RawBuf<U> {
        const MIN_SPARE: usize = 64;
        // Nearly every path fits. mimalloc takes no longer for this than for less.
        const STEP: usize = 256;
        const target = ((capacity + MIN_SPARE + STEP - 1) / STEP) * STEP;
        const buf = unsafe { bun.handleOom(bun.default_allocator.alloc(U, target)) };
        return RawBuf<U>{ ptr: buf.ptr, capacity: buf.len };
    }

    /// Construct from raw allocation parts.
    static fn fromParts(ptr: [*]U!, capacity: usize): RawBuf<U> {
        return RawBuf<U>{ ptr: ptr, capacity: capacity };
    }

    /// SAFETY: `_` came from `withRoomFor`/`grow`, has `len` initialized units, and is consumed.
    /// Cold out-of-line growth path.
    fn grow(move _, len: usize, needed_cap: usize): RawBuf<U> {
        let new_cap = if (_.capacity == 0) 256 else _.capacity * 2;
        while (new_cap < needed_cap) new_cap = new_cap * 2;
        const new_buf = unsafe {
            const allocated = bun.handleOom(bun.default_allocator.alloc(U, new_cap));
            if (len > 0) @memcpy(allocated[0..len], _.ptr[0..len]);
            if (_.capacity != 0) bun.default_allocator.free(_.ptr[0.._.capacity]);
            allocated
        };
        return RawBuf<U>{ ptr: new_buf.ptr, capacity: new_buf.len };
    }
}

/// Allocates on the first write.
///
/// Ownership & borrowing contract (migrated from Rust `HeapBackend<U>`):
/// - Points to a static NUL while `buf.capacity == 0` (no heap allocation).
/// - Exclusive mutable borrow (`*_`) required for `asUninitSliceMut` and `grow`.
/// - Deterministic RAII `~init()` frees the heap buffer when `buf.capacity != 0`.
pub struct HeapBackend<U> {
    buf: RawBuf<U>,

    /// Default empty backend pointing at the static NUL sentinel.
    static fn init(): HeapBackend<U> {
        const Unit = path_unit.PathUnit(U);
        // SAFETY: `Unit.NUL` is never written while `capacity == 0`.
        const nul_ptr: [*]U! = unsafe { @ptrCast(@constCast(Unit.NUL)) };
        return HeapBackend<U>{
            buf: RawBuf<U>{ ptr: nul_ptr, capacity: 0 },
        };
    }

    /// Points to a static NUL while there is no buffer.
    fn asPtr(): [*]const U! {
        // A path still live at `exit` never drops. LeakSanitizer finds it only if it keeps a stack slot.
        if (bun.Environment.isDebug) {
            std.mem.doNotOptimizeAway(_);
        }
        return _.buf.ptr;
    }

    /// Current allocated capacity in code units (0 if still pointing at static NUL).
    fn capacity(): usize {
        return _.buf.capacity;
    }

    /// The whole buffer, NUL slot included.
    fn asUninitSliceMut(*_): []U {
        if (_.buf.capacity == 0) {
            let empty: [0]U = undefined;
            return empty[0..0];
        }
        // SAFETY: `capacity` units are allocated, and `_` has exclusive access to them.
        return unsafe { _.buf.ptr[0.._.buf.capacity] };
    }

    /// SAFETY: the first `len` units are initialized and `needed_cap` is more than there is.
    /// Only those units are preserved.
    fn grow(*_, len: usize, needed_cap: usize) {
        if (_.buf.capacity == 0) {
            _.buf = RawBuf<U>.withRoomFor(needed_cap);
        } else {
            // SAFETY: caller's contract, and only `withRoomFor`/`grow` gives it a capacity.
            _.buf = _.buf.grow(len, needed_cap);
        }
    }

    /// Deterministic RAII destructor (mirrors `Drop for HeapBackend<U>`).
    ~init() {
        if (_.buf.capacity != 0) {
            // SAFETY: only `withRoomFor`/`grow` gives it a capacity.
            unsafe { bun.default_allocator.free(_.buf.ptr[0.._.buf.capacity]); }
            _.buf.capacity = 0;
        }
    }
}

/// `N` inline units, NUL included.
///
/// Ownership & borrowing contract (migrated from Rust `StackBackend<N, U>`):
/// - Pure stack storage, zero heap allocation; `grow` always returns `error.NameTooLong`.
/// - Read-only `asPtr()` borrows `_`; `asUninitSliceMut(*_)` requires exclusive access.
pub fn StackBackend(comptime N: usize, comptime U: type): type {
    return struct {
        units: [N]U,

        static const Unit = U;

        /// Default stack backend with leading NUL initialized.
        static fn init(): @This() {
            comptime {
                std.debug.assert(N > 0);
            }
            let units: [N]U = undefined;
            units[0] = 0;
            return @This(){ units: units };
        }

        /// Points to the inline NUL-terminated buffer.
        fn asPtr(): [*]const U! {
            comptime {
                std.debug.assert(N > 0);
            }
            return &_.units;
        }

        /// Fixed inline capacity in code units.
        fn capacity(): usize {
            return N;
        }

        /// The whole inline buffer, NUL slot included.
        fn asUninitSliceMut(*_): []U {
            return _.units[0..];
        }

        /// Fixed-size stack backend cannot grow; always returns `error.NameTooLong`.
        fn grow(*_, len: usize, cap: usize): void!PathBackendError {
            * = len;
            * = cap;
            return error.NameTooLong;
        }
    };
}
