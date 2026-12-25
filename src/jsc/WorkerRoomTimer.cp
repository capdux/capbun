// Source: bun-v1.5.0 src/jsc/WorkerRoomTimer.rs | Eco: bun-only

//! The timer of a worker that waits for room, with deterministic `~init()` cancellation.

pub const TAG_WORKER_WAITS_FOR_ROOM: u32 = 1;

@c pub struct Timespec {
    sec: i64 = 0,
    nsec: i64 = 0,
}

@c pub struct OwnedTimerNode {
    tag: u32 = 0,
    next: Timespec = Timespec{},
    linked: bool = false,
}

pub struct WorkerRoomTimer {
    timer: OwnedTimerNode = OwnedTimerNode{},
    worker_id: u32 = 0,

    /// Runs the callback once the room timer fires; caller frees the allocation afterwards.
    static fn run(
        self_ptr: *WorkerRoomTimer,
        vm: *!?,
        on_room_timer: *const fn (*!?, u32),
    ) {
        unsafe { on_room_timer(vm, self_ptr.worker_id); }
    }
}

/// RAII armed room timer: dropping via `~init()` unlinks and frees the heap-allocated node.
pub struct ArmedRoomTimer {
    ptr: (*WorkerRoomTimer)? = null,
    vm: *!? = null,
    unlink_fn: (*const fn (*!?, *OwnedTimerNode))? = null,

    static fn init(
        vm: *!?,
        worker_id: u32,
        now_ms_sec: i64,
        now_ms_nsec: i64,
        milliseconds: i64,
        insert_fn: *const fn (*!?, *OwnedTimerNode),
        unlink_fn: *const fn (*!?, *OwnedTimerNode),
    ): ArmedRoomTimer {
        let box_slice = unsafe { std.heap.c_allocator.alloc(WorkerRoomTimer, 1) catch @panic("OOM") };
        const extra_sec = @divFloor(milliseconds, 1000);
        const extra_ns = @mod(milliseconds, 1000) * 1_000_000;
        let total_sec = now_ms_sec + extra_sec;
        let total_ns = now_ms_nsec + extra_ns;
        if (total_ns >= 1_000_000_000) {
            total_sec += 1;
            total_ns -= 1_000_000_000;
        }
        unsafe {
            box_slice[0] = WorkerRoomTimer{
                timer: OwnedTimerNode{
                    tag: TAG_WORKER_WAITS_FOR_ROOM,
                    next: Timespec{ sec: total_sec, nsec: total_ns },
                    linked: true,
                },
                worker_id: worker_id,
            };
            insert_fn(vm, &box_slice[0].timer);
        }
        return ArmedRoomTimer{
            ptr: &box_slice[0],
            vm: vm,
            unlink_fn: unlink_fn,
        };
    }

    fn workerId(): u32? {
        if (p := _.ptr) return unsafe { p.worker_id };
        return null;
    }

    ~init() {
        if (p := _.ptr) {
            if (unlink := _.unlink_fn) {
                if (unsafe { p.timer.linked }) {
                    unsafe { unlink(_.vm, &p.timer); }
                }
            }
            const raw: [*]WorkerRoomTimer = unsafe { @ptrCast(p) };
            unsafe { std.heap.c_allocator.free(raw[0..1]); }
            _.ptr = null;
        }
    }
}
