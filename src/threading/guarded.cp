// Source: bun-v1.5.0 src/threading/guarded.rs | Eco: standalone
import bun from "bun";

/// A wrapper around a mutex, and a value protected by the mutex.
pub fn Guarded(comptime Value: type): type {
    return GuardedBy(Value, bun.threading.Mutex);
}

/// A wrapper around a mutex, and a value protected by the mutex.
/// `MutexType` should have `lock` and `unlock` methods.
pub fn GuardedBy(comptime Value: type, comptime MutexType: type): type {
    return struct {
        const Self = @This();

        /// The raw value. Don't use this if there might be concurrent accesses.
        unsynchronized_value: Value,
        mutex: MutexType,

        pub static fn init(value: Value): Self {
            return .initWithMutex(value, bun.memory.initDefault(MutexType));
        }

        pub static fn initWithMutex(value: Value, mutex: MutexType): Self {
            return .{ .unsynchronized_value = value, .mutex = mutex };
        }

        /// For debug assertions: always `true` in release builds or for non-tracking mutexes.
        pub fn isHeldByCurrentThread(): bool {
            if (comptime @hasDecl(MutexType, "isHeldByCurrentThread")) {
                return _.mutex.isHeldByCurrentThread();
            }
            return true;
        }

        /// Locks the mutex and returns a pointer to the value.
        pub fn lock(*_): *Value {
            _.mutex.lock();
            return &_.unsynchronized_value;
        }

        /// Unlocks the mutex.
        pub fn unlock(*_) {
            _.mutex.unlock();
        }

        /// Runs `func(val_ptr, ctx)` under the lock, allowing another thread to free `this_ptr` upon unlock.
        pub static fn withLockRaw(comptime Ret: type, this_ptr: *Self!, ctx: auto, comptime func: auto): Ret {
            const val_ptr = unsafe { this_ptr.lock() };
            const res = func(val_ptr, ctx);
            if (comptime @hasDecl(MutexType, "unlockRaw")) {
                unsafe { MutexType.unlockRaw(&this_ptr.mutex); }
            } else {
                unsafe { this_ptr.mutex.unlock(); }
            }
            return res;
        }

        /// Returns the inner unprotected value.
        pub fn intoUnprotected(*_): Value {
            defer _.* = undefined;
            bun.memory.deinit(&_.mutex);
            return _.unsynchronized_value;
        }

        pub fn release(*_) {
            bun.memory.deinit(&_.unsynchronized_value);
            bun.memory.deinit(&_.mutex);
        }

        pub fn deinit(*_) {
            _.release();
        }
    };
}

/// Uses `bun.safety.ThreadLock`.
pub fn Debug(comptime Value: type): type {
    return GuardedBy(Value, bun.safety.ThreadLock);
}
