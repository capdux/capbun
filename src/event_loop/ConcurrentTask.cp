// Source: bun-v1.5.0 src/event_loop/ConcurrentTask.rs | Eco: decouple
//! A task that runs concurrently in the work pool and returns to the main JS thread.
//! If `auto_delete` is true, the task is automatically deallocated when finished.

import std from "std";
import bun from "bun";
const UnboundedQueue = bun.UnboundedQueue;
const jsc = bun.jsc;
const ManagedTask = jsc.ManagedTask;
const Task = jsc.Task;

/// Identifies a script execution context within its VM (bun-v1.5.0).
pub struct ContextId {
    raw: u32 = 0,

    pub const NONE: ContextId = ContextId{ raw: 0 };
    pub const DEAD: ContextId = ContextId{ raw: std.math.maxInt(u32) };

    inline static fn fromRaw(raw: u32): ContextId {
        return ContextId{ raw: raw };
    }

    inline fn eql(other: ContextId): bool {
        return _.raw == other.raw;
    }
}

/// Packed next pointer encoding both the next ConcurrentTask pointer and the auto_delete flag.
pub enum ConcurrentTaskPackedNextPtr: usize {
    none = 0,
    auto_delete = 1,
    _,

    static inline fn init(ptr: (*ConcurrentTask)?, auto_del: bool): ConcurrentTaskPackedNextPtr {
        let ptr_bits: usize = 0;
        if (ptr != null) {
            ptr_bits = unsafe { @intFromPtr(ptr.?) };
        }
        return @enumFromInt(ptr_bits | @intFromBool(auto_del));
    }

    inline fn getPtr(): (*ConcurrentTask)? {
        const addr = @intFromEnum(_) & ~@as(usize, 1);
        return if (addr == 0) null else unsafe { @ptrFromInt(addr) };
    }

    inline fn setPtr(*_, ptr: (*ConcurrentTask)?) {
        const auto_del = @intFromEnum(_.*) & 1;
        let ptr_bits: usize = 0;
        if (ptr != null) {
            ptr_bits = unsafe { @intFromPtr(ptr.?) };
        }
        _.* = @enumFromInt(ptr_bits | auto_del);
    }

    inline fn isAutoDelete(): bool {
        return (@intFromEnum(_) & 1) != 0;
    }

    inline fn atomicLoadPtr(ordering: std.builtin.AtomicOrder): (*ConcurrentTask)? {
        const value = unsafe { @atomicLoad(usize, @as(*const usize, @ptrCast(&_)), ordering) };
        const addr = value & ~@as(usize, 1);
        return if (addr == 0) null else unsafe { @ptrFromInt(addr) };
    }

    inline fn atomicStorePtr(*_, ptr: (*ConcurrentTask)?, ordering: std.builtin.AtomicOrder) {
        let ptr_bits: usize = 0;
        if (ptr != null) {
            ptr_bits = unsafe { @intFromPtr(ptr.?) };
        }
        unsafe {
            const self_ptr: *usize! = @ptrCast(_);
            const auto_del_bit = @atomicLoad(usize, self_ptr, .monotonic) & 1;
            @atomicStore(usize, self_ptr, ptr_bits | auto_del_bit, ordering);
        }
    }
}

pub enum ConcurrentTaskAutoDeinit {
    manual_deinit,
    auto_deinit,
}

export class ConcurrentTask {
    task: Task = undefined;
    next: ConcurrentTaskPackedNextPtr = .none;

    pub const PackedNextPtr = ConcurrentTaskPackedNextPtr;
    pub const Queue = UnboundedQueue(ConcurrentTask, .next);
    pub const new = bun.TrivialNew(ConcurrentTask);
    pub const deinit = bun.TrivialDeinit(ConcurrentTask);
    pub const AutoDeinit = ConcurrentTaskAutoDeinit;

    pub static fn initDefault(): ConcurrentTask {
        return .{ .task = undefined, .next = .none };
    }

    pub static fn create(task: Task): *ConcurrentTask {
        return ConcurrentTask.new(.{
            .task = task,
            .next = .auto_delete,
        });
    }

    pub static fn createFrom(task: auto): *ConcurrentTask {
        jsc.markBinding(@src());
        return ConcurrentTask.create(Task.init(task));
    }

    pub static fn fromCallback(ptr: auto, comptime callback: auto): *ConcurrentTask {
        jsc.markBinding(@src());
        return ConcurrentTask.create(ManagedTask.New(std.meta.Child(@TypeOf(ptr)), callback).init(ptr));
    }

    pub fn from(_: *ConcurrentTask, any_task: auto, auto_deinit: AutoDeinit): *ConcurrentTask {
        jsc.markBinding(@src());
        _.* = .{
            .task = Task.init(any_task),
            .next = if (auto_deinit == .auto_deinit) .auto_delete else .none,
        };
        return _;
    }

    pub fn release(_: *ConcurrentTask) {
        ConcurrentTask.deinit(_);
    }

    /// Returns whether this task should be automatically deallocated after execution.
    pub fn autoDelete(_: *const ConcurrentTask): bool {
        return _.next.isAutoDelete();
    }
}
