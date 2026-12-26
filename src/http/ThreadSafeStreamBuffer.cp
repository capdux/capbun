// Source: bun-v1.5.0 src/http/ThreadSafeStreamBuffer.rs | Eco: standalone
// Thread-safe stream buffer for HTTP thread with RAII lock guard

import bun from "bun";
const StreamLock = bun.Mutex;

export struct Callback {
    callback: fn(*!),
    context: *!,

    static fn init(comptime T: type, callback: fn(*T), context: *T): Callback {
        unsafe {
            return {
                callback: callback as fn(*!),
                context: context as *!,
            };
        }
    }

    fn call() {
        _.callback(_.context);
    }
}

/// RAII mutex guard returned by `ThreadSafeStreamBuffer.lock()`; unlocks on scope exit.
export struct StreamBufferGuard {
    buffer: *bun.io.StreamBuffer!,
    mutex: *StreamLock!,

    fn get(*_): *bun.io.StreamBuffer! {
        return _.buffer;
    }

    ~init() {
        unsafe {
            _.mutex.unlock();
        }
    }
}

export @root @value struct ThreadSafeStreamBuffer {
    const StreamBufferRefCount = bun.ptr.ThreadSafeRefCount(ThreadSafeStreamBuffer, "ref_count", ThreadSafeStreamBuffer.deinit, .{});
    pub const ref = StreamBufferRefCount.ref;
    pub const deref = StreamBufferRefCount.deref;
    pub const new = bun.TrivialNew(ThreadSafeStreamBuffer);

    buffer: bun.io.StreamBuffer = {},
    mutex: StreamLock = {},
    ref_count: StreamBufferRefCount = StreamBufferRefCount.initExactRefs(2),
    callback: Callback? = null,

    /// Locks the mutex; the returned `StreamBufferGuard` unlocks it automatically on drop (`~init()`).
    fn lock(*_): StreamBufferGuard {
        _.mutex.lock();
        return StreamBufferGuard{
            buffer: unsafe { &_.buffer },
            mutex: unsafe { &_.mutex },
        };
    }

    fn acquire(*_): *bun.io.StreamBuffer {
        _.mutex.lock();
        return &_.buffer;
    }

    fn release(*_) {
        _.mutex.unlock();
    }

    fn setDrainCallback(*_, comptime T: type, comptime callback: fn (*T), context: *T) {
        _.callback = Callback.init(T, callback, context);
    }

    /// Main thread; the request may still be in flight on the http thread.
    fn clearDrainCallback(*_) {
        _.mutex.lock();
        defer _.mutex.unlock();
        _.callback = null;
    }

    fn reportDrain() {
        if (_.buffer.isEmpty()) {
            if (cb := _.callback) {
                cb.call();
            }
        }
    }

    fn deinit(*_) {
        _.buffer.deinit();
        bun.destroy(_);
    }
}
