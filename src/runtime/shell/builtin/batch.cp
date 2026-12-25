// Source: bun-v1.5.0 src/runtime/shell/builtin/batch.rs | Eco: bun-only

//! What touch, mkdir, ls, cp and rm share: pool tasks that each come back with something to print.

import builtin from "builtin";

pub type InterpreterPtr = *!?;
pub type NodeId = u32;
pub type Yield = u32;
pub type ExitCode = u8;
pub type FdSinkPtr = *!?;
pub type MemorySinkPtr = *!?;
pub type EbusyPtr = *!?;
pub type BatchPtr = *!?;

pub const YIELD_SUSPENDED: Yield = 0;

pub enum IoKind: u8 {
    Stdout = 1,
    Stderr = 2,
}

pub enum SinkKind: u8 {
    Fd = 0,
    Memory = 1,
}

pub @c {
    fn Bun__Batch__allocBytes(len: usize): ([*]u8!)?;
    fn Bun__Batch__freeBytes(ptr: ([*]u8!)?, cap: usize);
    fn Bun__Batch__allocQueueSlots(cap: usize): ([*]QueuedWrite!)?;
    fn Bun__Batch__freeQueueSlots(ptr: ([*]QueuedWrite!)?, cap: usize);

    fn Bun__Builtin__setRunningAndInitBatch(interp: InterpreterPtr, cmd: NodeId, tasks: usize);
    fn Bun__Builtin__getBatch(interp: InterpreterPtr, cmd: NodeId): BatchPtr;
    fn Bun__Builtin__fetchSubRunning(interp: InterpreterPtr, cmd: NodeId): usize;
    fn Bun__Builtin__loadRunning(interp: InterpreterPtr, cmd: NodeId): usize;
    fn Bun__Builtin__sinkKind(interp: InterpreterPtr, cmd: NodeId, kind: u8): u8;
    fn Bun__Builtin__fdSink(interp: InterpreterPtr, cmd: NodeId, kind: u8): FdSinkPtr;
    fn Bun__Builtin__memorySink(interp: InterpreterPtr, cmd: NodeId, kind: u8): MemorySinkPtr;
    fn Bun__Builtin__done(interp: InterpreterPtr, cmd: NodeId, exit_code: ExitCode): Yield;

    fn Bun__FdSink__enqueue(fd: FdSinkPtr, data: ([*]const u8!)?, len: usize): Yield;
    fn Bun__MemorySink__write(mem: MemorySinkPtr, data: ([*]const u8!)?, len: usize);

    fn Bun__Ebusy__nextFailure(
        ebusy: EbusyPtr,
        out_has_err: *bool!,
        out_err_ptr: *([*]u8!)?!,
        out_err_len: *usize!,
        out_err_cap: *usize!,
        out_out_ptr: *([*]u8!)?!,
        out_out_len: *usize!,
        out_out_cap: *usize!,
    ): bool;
    fn Bun__Ebusy__drop(ebusy: EbusyPtr);
}

/// Owned byte buffer (`Vec<u8>` equivalent) with deterministic RAII deallocation.
pub struct ByteBuf {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn empty(): ByteBuf {
        return ByteBuf{};
    }

    static fn fromRaw(ptr: ([*]u8!)?, len: usize, cap: usize): ByteBuf {
        return ByteBuf{ ptr: ptr, len: len, cap: cap };
    }

    fn isEmpty(): bool {
        return _.len == 0;
    }

    fn asConstPtr(): ([*]const u8!)? {
        if (p := _.ptr) {
            return unsafe { p as [*]const u8! };
        }
        return null;
    }

    fn takeAsQueued(*_): QueuedWrite {
        const entry = QueuedWrite{
            present: true,
            buf_ptr: _.ptr,
            buf_len: _.len,
            buf_cap: _.cap,
        };
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
        return entry;
    }

    fn reset(*_) {
        if (p := _.ptr) {
            const c = _.cap;
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
            unsafe { Bun__Batch__freeBytes(p, c); }
        } else {
            _.len = 0;
            _.cap = 0;
        }
    }

    ~init() {
        _.reset();
    }
}

/// A single entry in `Batch.writes` (`Option<Vec<u8>>`).
pub struct QueuedWrite {
    present: bool = false,
    buf_ptr: ([*]u8!)? = null,
    buf_len: usize = 0,
    buf_cap: usize = 0,

    static fn none(): QueuedWrite {
        return QueuedWrite{};
    }

    static fn fromBuf(move buf: ByteBuf): QueuedWrite {
        let owned = move buf;
        const entry = QueuedWrite{
            present: true,
            buf_ptr: owned.ptr,
            buf_len: owned.len,
            buf_cap: owned.cap,
        };
        owned.ptr = null;
        owned.len = 0;
        owned.cap = 0;
        return entry;
    }

    fn takeBuf(*_): ByteBuf? {
        if (!_.present) return null;
        const out = ByteBuf.fromRaw(_.buf_ptr, _.buf_len, _.buf_cap);
        _.present = false;
        _.buf_ptr = null;
        _.buf_len = 0;
        _.buf_cap = 0;
        return out;
    }

    fn dispose(*_) {
        if (_.present) {
            if (p := _.buf_ptr) {
                const c = _.buf_cap;
                _.buf_ptr = null;
                _.buf_len = 0;
                _.buf_cap = 0;
                unsafe { Bun__Batch__freeBytes(p, c); }
            }
            _.present = false;
        }
    }
}

/// Ring-buffer queue (`VecDeque<Option<Vec<u8>>>`) with deterministic RAII cleanup.
pub struct WriteQueue {
    slots: ([*]QueuedWrite!)? = null,
    head: usize = 0,
    len: usize = 0,
    cap: usize = 0,

    fn isEmpty(): bool {
        return _.len == 0;
    }

    fn grow(*_): bool {
        const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        const next_slots = unsafe { Bun__Batch__allocQueueSlots(new_cap) };
        if (next_slots == null) return false;
        if (next_slots != null) {
            let dst = next_slots.?;
            if (src := _.slots) {
                let i: usize = 0;
                while (i < _.len) : (i += 1) {
                    const src_idx = (_.head + i) % _.cap;
                    unsafe { dst[i] = src[src_idx]; }
                }
                unsafe { Bun__Batch__freeQueueSlots(src, _.cap); }
            }
        }
        _.slots = next_slots;
        _.head = 0;
        _.cap = new_cap;
        return true;
    }

    fn pushBack(*_, move entry: QueuedWrite): bool {
        let owned = move entry;
        if (_.len == _.cap) {
            if (!_.grow()) {
                owned.dispose();
                return false;
            }
        }
        if (_.slots != null) {
            let slots = _.slots.?;
            const tail = (_.head + _.len) % _.cap;
            unsafe { slots[tail] = owned; }
            _.len += 1;
            return true;
        }
        owned.dispose();
        return false;
    }

    fn popFront(*_): QueuedWrite? {
        if (_.len == 0) return null;
        if (slots := _.slots) {
            const entry = unsafe { slots[_.head] };
            _.head = (_.head + 1) % _.cap;
            _.len -= 1;
            return entry;
        }
        return null;
    }

    ~init() {
        if (slots := _.slots) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const idx = (_.head + i) % _.cap;
                let entry = unsafe { slots[idx] };
                entry.dispose();
            }
            const c = _.cap;
            _.slots = null;
            _.head = 0;
            _.len = 0;
            _.cap = 0;
            unsafe { Bun__Batch__freeQueueSlots(slots, c); }
        }
    }
}

/// Shared batch state for pool-backed shell builtins (`touch`, `mkdir`, `ls`, `cp`, `rm`).
pub struct Batch {
    failed: bool = false,
    /// An entry per write in flight. Any completion takes the oldest, and prints it if present.
    writes: WriteQueue = WriteQueue{},
    ebusy: EbusyPtr = null,

    static fn start(interp: InterpreterPtr, cmd: NodeId, tasks: usize) {
        unsafe { Bun__Builtin__setRunningAndInitBatch(interp, cmd, tasks); }
    }

    static fn of(interp: InterpreterPtr, cmd: NodeId): (*Batch!)? {
        const raw = unsafe { Bun__Builtin__getBatch(interp, cmd) };
        if (raw == null) return null;
        return unsafe { raw as *Batch! };
    }

    static fn report(
        interp: InterpreterPtr,
        cmd: NodeId,
        move err_buf: ByteBuf?,
        move out_buf: ByteBuf,
    ): Yield {
        if (batch := Batch.of(interp, cmd)) {
            * = unsafe { Bun__Builtin__fetchSubRunning(interp, cmd) };
            if (err_buf != null) {
                unsafe { batch.failed = true; }
            }
        }
        return Batch.print(interp, cmd, move err_buf, move out_buf);
    }

    static fn print(
        interp: InterpreterPtr,
        cmd: NodeId,
        move err_buf: ByteBuf?,
        move out_buf: ByteBuf,
    ): Yield {
        let out = move out_buf;
        if (eb := err_buf) {
            const stderr_kind = unsafe { Bun__Builtin__sinkKind(interp, cmd, 2) };
            if (stderr_kind == 0) {
                if (batch := Batch.of(interp, cmd)) {
                    const fd = unsafe { Bun__Builtin__fdSink(interp, cmd, 2) };
                    const entry = out.takeAsQueued();
                    unsafe { * = batch.writes.pushBack(move entry); }
                    return unsafe { Bun__FdSink__enqueue(fd, eb.asConstPtr(), eb.len) };
                }
                return YIELD_SUSPENDED;
            } else {
                const mem = unsafe { Bun__Builtin__memorySink(interp, cmd, 2) };
                unsafe { Bun__MemorySink__write(mem, eb.asConstPtr(), eb.len); }
            }
        }
        const stdout_kind = unsafe { Bun__Builtin__sinkKind(interp, cmd, 1) };
        if (stdout_kind == 0) {
            if (batch := Batch.of(interp, cmd)) {
                const has_queued = unsafe { !batch.writes.isEmpty() };
                // An empty write completes at once, which releases what the oldest entry holds back.
                if (!out.isEmpty() || has_queued) {
                    const fd = unsafe { Bun__Builtin__fdSink(interp, cmd, 1) };
                    unsafe { * = batch.writes.pushBack(QueuedWrite.none()); }
                    return unsafe { Bun__FdSink__enqueue(fd, out.asConstPtr(), out.len) };
                }
            }
        } else {
            const mem = unsafe { Bun__Builtin__memorySink(interp, cmd, 1) };
            unsafe { Bun__MemorySink__write(mem, out.asConstPtr(), out.len); }
        }
        return Batch.settle(interp, cmd);
    }

    /// Whether the write failed makes no difference.
    static fn onWrite(interp: InterpreterPtr, cmd: NodeId): Yield {
        if (batch := Batch.of(interp, cmd)) {
            const popped = unsafe { batch.writes.popFront() };
            if (entry := popped) {
                let mut_entry = entry;
                if (out := mut_entry.takeBuf()) {
                    return Batch.print(interp, cmd, null, move out);
                }
            }
        }
        return Batch.settle(interp, cmd);
    }

    static fn settle(interp: InterpreterPtr, cmd: NodeId): Yield {
        const batch_opt = Batch.of(interp, cmd);
        if (batch_opt == null) return YIELD_SUSPENDED;
        const batch = batch_opt.?;
        const running = unsafe { Bun__Builtin__loadRunning(interp, cmd) };
        const has_writes = unsafe { !batch.writes.isEmpty() };
        if (running > 0 || has_writes) {
            return YIELD_SUSPENDED;
        }
        // These errors do not change the exit code.
        if (builtin.os.tag == .windows) {
            const ebusy = unsafe { batch.ebusy };
            if (ebusy != null) {
                let has_err = false;
                let err_ptr: ([*]u8!)? = null;
                let err_len: usize = 0;
                let err_cap: usize = 0;
                let out_ptr: ([*]u8!)? = null;
                let out_len: usize = 0;
                let out_cap: usize = 0;
                const got = unsafe {
                    Bun__Ebusy__nextFailure(
                        ebusy,
                        &has_err,
                        &err_ptr,
                        &err_len,
                        &err_cap,
                        &out_ptr,
                        &out_len,
                        &out_cap,
                    )
                };
                if (got) {
                    const err_opt: ByteBuf? = if (has_err)
                        ByteBuf.fromRaw(err_ptr, err_len, err_cap)
                    else
                        null;
                    const out_buf = ByteBuf.fromRaw(out_ptr, out_len, out_cap);
                    return Batch.print(interp, cmd, move err_opt, move out_buf);
                }
            }
        }
        const exit_code: ExitCode = if (unsafe { batch.failed }) 1 else 0;
        return unsafe { Bun__Builtin__done(interp, cmd, exit_code) };
    }

    ~init() {
        _.writes.~init();
        if (_.ebusy != null) {
            const p = _.ebusy;
            _.ebusy = null;
            unsafe { Bun__Ebusy__drop(p); }
        }
    }
}
