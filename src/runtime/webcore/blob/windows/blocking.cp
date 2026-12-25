// Source: bun-v1.5.0 src/runtime/webcore/blob/windows/blocking.rs | Eco: bun-only

//! Pipes and consoles have no readiness polling on Windows, so jobs use blocking calls that can be cancelled.

pub type RunningJobPtr = *!?;
pub type OffThreadPtr = *!?;
pub type CancelTokensPtr = *!?;
pub type InterruptTokenPtr = *!?;
pub type WorkContextPtr = *!?;

/// NPFS copies a pending write into nonpaged pool.
pub const MAX_WRITE_LEN: usize = 64 * 1024 * 1024;
pub const ERRNO_ECANCELED: i32 = 125;

pub enum SysTag: u8 {
    Read = 0,
    Write = 1,
}

pub struct SysError {
    errno: i32 = 0,
    tag: SysTag = .Read,

    static fn fromCode(errno_code: i32, tag: SysTag): SysError {
        return SysError{ errno: errno_code, tag: tag };
    }
}

pub union(enum) IoResult {
    ok: usize,
    @"err": SysError,
}

/// Mutable byte cursor matching `bun_core::vec::BorrowedCursor`.
pub struct BorrowedCursor {
    ptr: ([*]u8!)? = null,
    capacity: usize = 0,
    filled: usize = 0,

    fn writableLen(): usize {
        if (_.filled >= _.capacity) {
            return 0;
        }
        return _.capacity - _.filled;
    }

    fn advance(*_, count: usize) {
        const next = _.filled + count;
        _.filled = if (next <= _.capacity) next else _.capacity;
    }
}

pub const BlockingWorkFn = *const fn (
    off_thread: OffThreadPtr,
    io: *const BlockingIo!,
    ctx: WorkContextPtr,
) callconv(.c) void;

pub const BlockingTaskEntryFn = *const fn (payload: *!?) callconv(.c) void;

pub @c {
    fn Bun__RunningJob__sharedClone(job: RunningJobPtr): CancelTokensPtr;
    fn Bun__RunningJob__offThread(job: RunningJobPtr): OffThreadPtr;
    fn Bun__RunningJob__finish(job: RunningJobPtr);
    fn Bun__RunningJob__drop(job: RunningJobPtr);

    fn Bun__CancelTokens__drop(tokens: CancelTokensPtr);
    fn Bun__CancelTokens__readInterruptible(
        tokens: CancelTokensPtr,
        fd: i32,
        buf: [*]u8!,
        buf_len: usize,
        has_offset: bool,
        offset: i64,
        out_bytes: *usize!,
        out_errno: *i32!,
        out_canceled: *bool!,
    ): bool;
    fn Bun__CancelTokens__writeInterruptible(
        tokens: CancelTokensPtr,
        fd: i32,
        buf: [*]const u8!,
        buf_len: usize,
        out_bytes: *usize!,
        out_errno: *i32!,
        out_canceled: *bool!,
    ): bool;

    fn Bun__iocp__blockingSpawn(
        job: RunningJobPtr,
        work_fn: BlockingWorkFn,
        work_ctx: WorkContextPtr,
    );
}

/// Owning handle for a running `OwnedJob<Shared = CancelTokens>`.
pub struct RunningJob {
    raw: RunningJobPtr = null,

    static fn fromRaw(raw: RunningJobPtr): RunningJob {
        return RunningJob{ raw: raw };
    }

    fn sharedClone(): BlockingIo {
        const cloned = unsafe { Bun__RunningJob__sharedClone(_.raw) };
        return BlockingIo{ tokens: cloned };
    }

    fn offThread(): OffThreadPtr {
        return unsafe { Bun__RunningJob__offThread(_.raw) };
    }

    /// Consumes the job handle and signals completion on the JS thread.
    fn finish(move _) {
        const raw = _.raw;
        if (raw != null) {
            unsafe {
                Bun__RunningJob__finish(raw);
            }
        }
    }

    /// Transfers raw ownership out to the blocking pool without running `~init()`.
    fn intoRaw(move _): RunningJobPtr {
        return _.raw;
    }

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__RunningJob__drop(_.raw);
            }
            _.raw = null;
        }
    }
}

/// Blocking Windows I/O wrapper paired with per-direction cancellation tokens.
pub struct BlockingIo {
    tokens: CancelTokensPtr = null,

    /// An overlapped device rejects a read without an offset.
    fn read(fd: i32, buf: *BorrowedCursor, offset: u64?): IoResult {
        const avail = buf.writableLen();
        if (buf.ptr == null || avail == 0) {
            return IoResult{ ok: 0 };
        }
        const dst = unsafe { buf.ptr.? + buf.filled };
        const has_offset = offset != null;
        const offset_i64: i64 = if (o := offset) o as i64 else 0;

        let nread: usize = 0;
        let err_code: i32 = 0;
        let canceled = false;
        const ok = unsafe {
            Bun__CancelTokens__readInterruptible(
                _.tokens,
                fd,
                dst,
                avail,
                has_offset,
                offset_i64,
                &nread,
                &err_code,
                &canceled,
            )
        };
        if (canceled) {
            return IoResult{ @"err": SysError.fromCode(ERRNO_ECANCELED, .Read) };
        }
        if (!ok) {
            return IoResult{ @"err": SysError.fromCode(err_code, .Read) };
        }
        buf.advance(nread);
        return IoResult{ ok: nread };
    }

    fn write(fd: i32, bytes: string): IoResult {
        const capped_len = if (bytes.len < MAX_WRITE_LEN) bytes.len else MAX_WRITE_LEN;
        let nwritten: usize = 0;
        let err_code: i32 = 0;
        let canceled = false;
        const ok = unsafe {
            Bun__CancelTokens__writeInterruptible(
                _.tokens,
                fd,
                bytes.ptr,
                capped_len,
                &nwritten,
                &err_code,
                &canceled,
            )
        };
        if (canceled) {
            return IoResult{ @"err": SysError.fromCode(ERRNO_ECANCELED, .Write) };
        }
        if (!ok) {
            return IoResult{ @"err": SysError.fromCode(err_code, .Write) };
        }
        return IoResult{ ok: nwritten };
    }

    ~init() {
        if (_.tokens != null) {
            unsafe {
                Bun__CancelTokens__drop(_.tokens);
            }
            _.tokens = null;
        }
    }
}

/// Runs `work`, off the work pool if it can block, and then finishes the job.
pub fn runAndFinish(
    move job: RunningJob,
    can_block: bool,
    work: BlockingWorkFn,
    work_ctx: WorkContextPtr,
) {
    if (can_block) {
        const raw_job = job.intoRaw();
        unsafe {
            Bun__iocp__blockingSpawn(raw_job, work, work_ctx);
        }
        return;
    }

    const io = job.sharedClone();
    const off = job.offThread();
    unsafe {
        work(off, &io, work_ctx);
    }
    job.finish();
}
