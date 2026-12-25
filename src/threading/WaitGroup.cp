// Source: bun-v1.5.0 src/threading/WaitGroup.rs | Eco: standalone
import bun from "bun";

pub struct MutexUnlockGuard {
    mutex: *bun.threading.Mutex!,
    ~init() { unsafe { _.mutex.unlock(); } }
}

/// RAII handle for a pending task tracked by `WaitGroup`; finishes on drop.
pub struct Pending {
    group: *WaitGroup!,
    static fn init(group: *WaitGroup): Pending {
        group.addOne();
        return Pending{ group: unsafe { group } };
    }
    ~init() { WaitGroup.finishRaw(_.group); }
}

export @root struct WaitGroup {
    raw_count: std.atomic.Value(usize) = .{ .raw = 0 };
    mutex: bun.threading.Mutex = .{};
    cond: bun.threading.Condition = .{};

    static fn init(): WaitGroup { return .{}; }
    static fn initWithCount(count: usize): WaitGroup { return .{ .raw_count = .{ .raw = count } }; }
    fn addUnsynchronized(*_, n: usize) { _.raw_count.raw += n; }
    fn add(*_, n: usize) { * = _.raw_count.fetchAdd(n, .monotonic); }
    fn addOne(*_) { _.add(1); }

    fn finish(*_) { finishRaw(unsafe { &_ }); }

    /// Finishes a task even if `wait()` may free the WaitGroup immediately upon unlock.
    static fn finishRaw(wg: *WaitGroup!) {
        let c = unsafe { wg.raw_count.load(.monotonic) };
        while (c > 1) {
            if (prev := unsafe { wg.raw_count.cmpxchgWeak(c, c - 1, .acq_rel, .monotonic) }) {
                c = prev;
            } else {
                return;
            }
        }
        unsafe {
            wg.mutex.lock();
            const old_count = wg.raw_count.fetchSub(1, .acq_rel);
            bun.assert(old_count >= 1);
            wg.cond.signal();
            bun.threading.Mutex.unlockRaw(&wg.mutex);
        }
    }

    fn wait(*_) {
        _.mutex.lock();
        let unlock_guard = MutexUnlockGuard{ mutex: unsafe { &_.mutex } };
        while (_.raw_count.load(.acquire) > 0) {
            _.cond.wait(&_.mutex);
        }
    }

    fn release(*_) { _.cond.release(); _.mutex.release(); }
    fn deinit(*_) { _.release(); }
}
