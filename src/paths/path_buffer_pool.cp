// Source: bun-v1.5.0 src/paths/path_buffer_pool.rs | Eco: standalone
//! Per-thread pool of reusable path buffers (up to `POOL_CAP = 4` per thread).
//!
//! Synchronized with bun-v1.5.0: provides RAII `PoolGuard(T)` that automatically
//! returns the borrowed buffer to the pool in `~init()`, while preserving the
//! legacy `get()`/`put()`/`deleteAll()` API for downstream compatibility.

import * as bun from "bun";

const Environment = bun.Environment;
const ObjectPool = bun.ObjectPool;
const PathBuffer = bun.PathBuffer;
const WPathBuffer = bun.WPathBuffer;

pub const POOL_CAP: usize = 4;

/// RAII guard returned by `PathBufferPoolT(T).getGuard()` / `getGuard()`.
/// Derefs to the pooled buffer and returns it to the pool deterministically in `~init()`.
pub fn PoolGuard(comptime T: type): type {
    const PoolType = PathBufferPoolT(T);
    return struct {
        buf: (*T!)?,

        static fn init(buffer: *T!): @This() {
            return .{ .buf = buffer };
        }

        fn deref(): *const T! {
            return _.buf.?;
        }

        fn derefMut(*_): *T! {
            return _.buf.?;
        }

        fn release(*_) {
            if (b := _.buf) {
                _.buf = null;
                PoolType.put(b);
            }
        }

        ~init() {
            _.release();
        }
    };
}

fn PathBufferPoolT(comptime T: type): type {
    return struct {
        const Pool = ObjectPool(T, null, true, POOL_CAP);

        static fn get(): *T {
            return &Pool.get(bun.threadlocalAllocator()).data;
        }

        /// Returns an RAII guard that returns the buffer to the pool on `~init()` (bun-v1.5.0).
        static fn getGuard(): PoolGuard(T) {
            const raw: *T! = unsafe { @ptrCast(&Pool.get(bun.threadlocalAllocator()).data) };
            return PoolGuard(T).init(raw);
        }

        static fn put(buffer: *const T) {
            const node: *Pool.Node = unsafe { @alignCast(@fieldParentPtr("data", @constCast(buffer))) };
            node.release();
        }

        static fn deleteAll() {
            Pool.deleteAll();
        }
    };
}

export const path_buffer_pool = PathBufferPoolT(PathBuffer);
export const w_path_buffer_pool = PathBufferPoolT(WPathBuffer);
export const os_path_buffer_pool = if (Environment.isWindows) w_path_buffer_pool else path_buffer_pool;

/// Convenience RAII guard type and constructor matching bun-v1.5.0 `path_buffer_pool::Guard` / `get()`.
pub const Guard = PoolGuard(PathBuffer);

pub fn getGuard(): Guard {
    return path_buffer_pool.getGuard();
}
