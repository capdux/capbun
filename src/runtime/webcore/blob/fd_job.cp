// Source: bun-v1.5.0 src/runtime/webcore/blob/fd_job.rs | Eco: bun-only

//! A read or write on the work pool that leaves it while its descriptor is not ready.

pub type SystemErrorPtr = *!?;
pub type ParkingPtr = *!?;
pub type PollerPtr = *!?;
pub type SuspendedPtr = *!?;
pub type RunningJobPtr = *!?;
pub type JsThreadPtr = *!?;
pub type OpContextPtr = *!?;
pub type JsStatePtr = *!?;

pub const O_NONBLOCK: i32 = 0x0800;
pub const O_CLOEXEC: i32 = 0x80000;
pub const DEFAULT_PERMISSION: u32 = 0o666;
pub const ERRNO_ENOENT: i32 = 2;

pub err JsError {
    PendingException,
}

/// Progress outcome of an off-thread descriptor operation.
pub enum Step: u8 {
    Done = 0,
    /// Call again when the descriptor is ready.
    Wait = 1,
    /// Call again now, unless the job was cancelled.
    Again = 2,
}

/// Readiness direction waited on by the lazy poller.
pub enum Interest: u8 {
    Read = 0,
    Write = 1,
}

/// Input target for `open`: an existing file descriptor or a filesystem path.
pub union(enum) PathOrFileDescriptor {
    fd: i32,
    path: string,
}

pub const OpOpenFn = *const fn (op: OpContextPtr, out_fd: *i32!, out_owned: *bool!, out_step: *u8!, out_err: *SystemErrorPtr!) callconv(.c) bool;
pub const OpStepFn = *const fn (op: OpContextPtr, fd: i32, ready: bool, out_step: *u8!, out_err: *SystemErrorPtr!) callconv(.c) bool;
pub const OpThenFn = *const fn (op: OpContextPtr, err_box: SystemErrorPtr, js: JsStatePtr) callconv(.c) bool;
pub const OpDropFn = *const fn (op: OpContextPtr) callconv(.c) void;

/// Virtual table implementing the `FdOp` trait for an off-thread descriptor job.
@c pub struct FdOpVTable {
    interest: u8,
    open_fn: OpOpenFn,
    step_fn: OpStepFn,
    then_fn: OpThenFn,
    drop_fn: OpDropFn,
}

pub @c {
    fn Bun__SystemError__drop(err_ptr: SystemErrorPtr);
    fn Bun__SystemError__fromErrno(errno: i32): SystemErrorPtr;
    fn Bun__SystemError__getErrno(err_ptr: SystemErrorPtr): i32;
    fn Bun__SystemError__withPath(err_ptr: SystemErrorPtr, ptr: [*]const u8!, len: usize): SystemErrorPtr;
    fn Bun__SystemError__withPathLike(err_ptr: SystemErrorPtr, is_fd: bool, fd: i32, ptr: ([*]const u8!)?, len: usize): SystemErrorPtr;
    fn Bun__sys__closeFd(fd: i32);
    fn Bun__sys__openWithParents(
        path_ptr: [*]const u8!,
        path_len: usize,
        flags: i32,
        mode: u32,
        mkdirp: *bool!,
        out_fd: *i32!,
        out_err: *SystemErrorPtr!,
    ): bool;
    fn Bun__FdJob__schedule(
        cx: JsThreadPtr,
        vtable: *const FdOpVTable!,
        op: OpContextPtr,
        js: JsStatePtr,
    );
    fn Bun__FdJob__shared(job: RunningJobPtr): ParkingPtr;
    fn Bun__FdJob__finish(job: RunningJobPtr, err_ptr: SystemErrorPtr);
    fn Bun__FdJob__suspend(job: RunningJobPtr, interest: u8, fd: i32, fd_owned: bool): SuspendedPtr;
    fn Bun__FdJob__pollerAdmit(parking: ParkingPtr, fd: i32, out_poller: *PollerPtr!, out_err: *SystemErrorPtr!): bool;
    fn Bun__FdJob__pollerPark(poller: PollerPtr, suspended: SuspendedPtr);
    fn Bun__FdJob__checkCancelled(parking: ParkingPtr, fd: i32, out_err: *SystemErrorPtr!): bool;
    fn Bun__Suspended__shared(suspended: SuspendedPtr): ParkingPtr;
    fn Bun__Suspended__setOutcome(suspended: SuspendedPtr, err_ptr: SystemErrorPtr);
    fn Bun__Suspended__resume(suspended: SuspendedPtr);
    fn Bun__Suspended__drop(suspended: SuspendedPtr);
}

/// Owning `Box<SystemError>` handle with deterministic RAII release.
pub struct SystemErrorBox {
    ptr: SystemErrorPtr = null,

    static fn fromRaw(ptr: SystemErrorPtr): SystemErrorBox {
        return SystemErrorBox{ ptr: ptr };
    }

    static fn fromErrno(errno: i32): SystemErrorBox {
        return SystemErrorBox{ ptr: unsafe { Bun__SystemError__fromErrno(errno) } };
    }

    fn takeRaw(*_): SystemErrorPtr {
        const out = _.ptr;
        _.ptr = null;
        return out;
    }

    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { Bun__SystemError__drop(p); }
        }
    }
}

/// Borrowed or owned file descriptor held by an `FdJob`.
pub struct JobFd {
    fd: i32 = -1,
    owned: bool = false,

    static fn borrowed(fd: i32): JobFd {
        return JobFd{ fd: fd, owned: false };
    }

    static fn opened(fd: i32): JobFd {
        return JobFd{ fd: fd, owned: true };
    }

    fn raw(): i32 {
        return _.fd;
    }

    fn isOwned(): bool {
        return _.owned;
    }

    fn releaseOwnership(*_): i32 {
        const out = _.fd;
        _.owned = false;
        return out;
    }

    ~init() {
        if (_.owned && _.fd >= 0) {
            const fd_to_close = _.fd;
            _.owned = false;
            _.fd = -1;
            unsafe { Bun__sys__closeFd(fd_to_close); }
        }
    }
}

/// Descriptor readiness registration paired with its `JobFd` ownership.
pub struct FdWait {
    interest: Interest = Interest.Read,
    job_fd: JobFd = JobFd.borrowed(-1),

    static fn create(interest: Interest, move job_fd_in: JobFd): FdWait {
        const raw_fd = job_fd_in.fd;
        const is_owned = job_fd_in.owned;
        job_fd_in.owned = false;
        return FdWait{
            interest: interest,
            job_fd: JobFd{ fd: raw_fd, owned: is_owned },
        };
    }

    fn fd(): i32 {
        return _.job_fd.raw();
    }

    fn intoSuspendedParts(*_): i32 {
        return _.job_fd.releaseOwnership();
    }

    ~init() {
        _.job_fd.~init();
    }
}

/// Parked work-pool job waiting in the lazy poller.
pub struct Parked {
    suspended: SuspendedPtr = null,

    static fn fromRaw(suspended: SuspendedPtr): Parked {
        return Parked{ suspended: suspended };
    }

    fn parking(): ParkingPtr {
        return unsafe { Bun__Suspended__shared(_.suspended) };
    }

    /// Deliver readiness outcome and resume the suspended job.
    fn wake(*_, outcome_errno: i32) {
        const s = _.suspended;
        _.suspended = null;
        if (s != null) {
            let err_ptr: SystemErrorPtr = null;
            if (outcome_errno != 0) {
                err_ptr = unsafe { Bun__SystemError__fromErrno(outcome_errno) };
            }
            unsafe {
                Bun__Suspended__setOutcome(s, err_ptr);
                Bun__Suspended__resume(s);
            }
        }
    }

    ~init() {
        if (s := _.suspended) {
            _.suspended = null;
            unsafe { Bun__Suspended__drop(s); }
        }
    }
}

/// Off-thread descriptor job driver corresponding to `FdJob<Op>`.
pub struct FdJob {
    vtable: *const FdOpVTable!,
    op: OpContextPtr = null,
    result_err: SystemErrorBox = SystemErrorBox.fromRaw(null),

    static fn schedule(
        vtable: *const FdOpVTable!,
        op: OpContextPtr,
        js: JsStatePtr,
        cx: JsThreadPtr,
    ) {
        unsafe { Bun__FdJob__schedule(cx, vtable, op, js); }
    }

    fn run(*_, job: RunningJobPtr) {
        let fd_raw: i32 = -1;
        let fd_owned: bool = false;
        let step_raw: u8 = 0;
        let err_ptr: SystemErrorPtr = null;
        const ok = unsafe { _.vtable.open_fn(_.op, &fd_raw, &fd_owned, &step_raw, &err_ptr) };
        if (ok) {
            let jfd = JobFd{ fd: fd_raw, owned: fd_owned };
            const interest: Interest = @enumFromInt(_.vtable.interest);
            let wait = FdWait.create(interest, move jfd);
            const step: Step = @enumFromInt(step_raw);
            _.advance(job, move wait, step, null);
        } else {
            _.finish(job, SystemErrorBox.fromRaw(err_ptr));
        }
    }

    fn resumeJob(*_, job: RunningJobPtr, move wait: FdWait, woken_err: SystemErrorPtr) {
        let step = Step.Done;
        let err_ptr = woken_err;
        if (err_ptr == null) {
            let step_raw: u8 = 0;
            const ok = unsafe { _.vtable.step_fn(_.op, wait.fd(), true, &step_raw, &err_ptr) };
            if (ok) {
                step = @enumFromInt(step_raw);
            }
        }
        _.advance(job, move wait, step, err_ptr);
    }

    fn then(*_, js: JsStatePtr)!JsError {
        const err_ptr = _.result_err.takeRaw();
        const op_ptr = _.op;
        _.op = null;
        const ok = unsafe { _.vtable.then_fn(op_ptr, err_ptr, js) };
        if (!ok) return error.PendingException;
    }

    fn advance(*_, job: RunningJobPtr, move wait: FdWait, initial_step: Step, initial_err: SystemErrorPtr) {
        let cur_step = initial_step;
        let cur_err = initial_err;
        while (true) {
            if (cur_err != null) {
                break;
            }
            switch (cur_step) {
                .Done => break,
                .Wait => {
                    const shared = unsafe { Bun__FdJob__shared(job) };
                    let poller: PollerPtr = null;
                    let admit_err: SystemErrorPtr = null;
                    if (unsafe { Bun__FdJob__pollerAdmit(shared, wait.fd(), &poller, &admit_err) }) {
                        const is_owned = wait.job_fd.isOwned();
                        const fd_raw = wait.intoSuspendedParts();
                        const suspended = unsafe {
                            Bun__FdJob__suspend(job, @intFromEnum(wait.interest), fd_raw, is_owned)
                        };
                        unsafe { Bun__FdJob__pollerPark(poller, suspended); }
                        return;
                    }
                    cur_err = admit_err;
                    break;
                },
                .Again => {
                    const shared = unsafe { Bun__FdJob__shared(job) };
                    let cancel_err: SystemErrorPtr = null;
                    if (unsafe { Bun__FdJob__checkCancelled(shared, wait.fd(), &cancel_err) }) {
                        let next_step: u8 = 0;
                        let step_err: SystemErrorPtr = null;
                        const ok = unsafe { _.vtable.step_fn(_.op, wait.fd(), false, &next_step, &step_err) };
                        if (ok) {
                            cur_step = @enumFromInt(next_step);
                        } else {
                            cur_err = step_err;
                        }
                    } else {
                        cur_err = cancel_err;
                        break;
                    }
                },
            }
        }
        wait.~init();
        _.finish(job, SystemErrorBox.fromRaw(cur_err));
    }

    fn finish(*_, job: RunningJobPtr, move err_box: SystemErrorBox) {
        const raw_err = err_box.takeRaw();
        unsafe { Bun__FdJob__finish(job, raw_err); }
    }

    ~init() {
        _.result_err.~init();
        if (op_ptr := _.op) {
            _.op = null;
            unsafe { _.vtable.drop_fn(op_ptr); }
        }
    }
}

/// Outcome of `open`: either an owned/borrowed `JobFd` or an owned `SystemErrorBox`.
pub union(enum) OpenResult {
    ok: JobFd,
    failed: SystemErrorBox,

    ~init() {
        switch (*_) {
            .ok *fd => fd.~init(),
            .failed *e => e.~init(),
        }
    }
}

/// Open a `PathOrFileDescriptor` with `O_NONBLOCK | O_CLOEXEC` and optional parent creation.
pub fn open(file: PathOrFileDescriptor, flags: i32, mkdirp: bool): OpenResult {
    let path: string = "";
    switch (file) {
        .fd raw_fd => return OpenResult{ ok: JobFd.borrowed(raw_fd) },
        .path p => path = p,
    }
    let do_mkdirp = mkdirp;
    const open_flags = flags | O_NONBLOCK | O_CLOEXEC;
    let out_fd: i32 = -1;
    let out_err: SystemErrorPtr = null;
    const ok = unsafe {
        Bun__sys__openWithParents(
            path.ptr,
            path.len,
            open_flags,
            DEFAULT_PERMISSION,
            &do_mkdirp,
            &out_fd,
            &out_err,
        )
    };
    if (ok) {
        return OpenResult{ ok: JobFd.opened(out_fd) };
    }
    // mkdir failed: a compiled program reports the resolved path, not the one in the script.
    if (do_mkdirp && unsafe { Bun__SystemError__getErrno(out_err) } == ERRNO_ENOENT) {
        const with_path = unsafe { Bun__SystemError__withPath(out_err, path.ptr, path.len) };
        return OpenResult{ failed: SystemErrorBox.fromRaw(with_path) };
    }
    const decorated = unsafe {
        Bun__SystemError__withPathLike(out_err, false, -1, path.ptr, path.len)
    };
    return OpenResult{ failed: SystemErrorBox.fromRaw(decorated) };
}
