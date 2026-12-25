// Source: bun-v1.5.0 src/sys/windows/pipe_readers.rs | Eco: decouple
//! Tracks concurrent readers on synchronous Windows pipes (including shared stdin state).

pub type DWORD = u32;
pub type NTSTATUS = i32;
pub type HANDLE = *!?;

const WAIT_OBJECT_0: DWORD = 0;
const STATUS_SUCCESS: NTSTATUS = 0;
const STD_INPUT_HANDLE: DWORD = @bitCast(@as(i32, -10));

@c {
    fn WaitForSingleObject(hHandle: HANDLE, dwMilliseconds: DWORD): DWORD;
    fn GetStdHandle(nStdHandle: DWORD): HANDLE;
    fn NtCompareObjects(FirstObjectHandle: HANDLE, SecondObjectHandle: HANDLE): NTSTATUS;
}

fn invalidHandleValue(): HANDLE {
    return unsafe { @ptrFromInt(@as(usize, @bitCast(@as(isize, -1)))) };
}

fn isValidHandle(h: HANDLE): bool {
    return h != null && h != invalidHandleValue();
}

/// Non-blocking snapshot of whether `pipe` has no request in progress.
pub fn isPipeIdle(pipe: HANDLE): bool {
    return unsafe { WaitForSingleObject(pipe, 0) } == WAIT_OBJECT_0;
}

pub enum FdKind: u8 {
    crt,
    system,
}

pub struct Fd {
    kind_val: FdKind = .crt,
    crt_fd: i32 = -1,
    system_handle: HANDLE = null,

    static fn fromCrt(fd: i32): Fd {
        return Fd{ kind_val: .crt, crt_fd: fd, system_handle: null };
    }

    static fn fromSystem(h: HANDLE): Fd {
        return Fd{ kind_val: .system, crt_fd: -1, system_handle: h };
    }

    static fn stdin(): Fd {
        return Fd.fromSystem(unsafe { GetStdHandle(STD_INPUT_HANDLE) });
    }

    fn kind(): FdKind { return _.kind_val; }
    fn crt(): i32 { return _.crt_fd; }
    fn handle(): HANDLE { return _.system_handle; }
}

pub fn isSameObject(a: Fd, b: Fd): bool {
    const ha = a.handle();
    const hb = b.handle();
    if (!isValidHandle(ha) || !isValidHandle(hb)) return false;
    return unsafe { NtCompareObjects(ha, hb) } == STATUS_SUCCESS;
}

fn isStdin(fd: Fd): bool {
    if (fd.kind() == .crt) return fd.crt() == 0;
    return isSameObject(fd, Fd.stdin());
}

/// Who reads from a synchronous pipe.
pub struct PipeReaders {
    has_stream_reader: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),
    has_concurrent_reader: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),
    ref_count: std.atomic.Value(usize) = std.atomic.Value(usize).init(1),
    is_static: bool = false,

    fn addStreamReader(*_) {
        if (_.has_stream_reader.swap(true, .seq_cst)) {
            _.markConcurrentReader();
        }
    }

    fn markConcurrentReader(*_) {
        _.has_concurrent_reader.store(true, .seq_cst);
    }

    fn hasConcurrentReader(): bool {
        return _.has_concurrent_reader.load(.seq_cst);
    }

    /// Best-effort check that a call will not block behind a concurrent reader.
    /// The caller has no request in progress on `pipe`.
    fn isSoleReader(*_, pipe: HANDLE): bool {
        if (!_.hasConcurrentReader() && !isPipeIdle(pipe)) {
            _.markConcurrentReader();
        }
        return !_.hasConcurrentReader();
    }
}

let stdin_readers: PipeReaders = PipeReaders{ is_static: true };

/// Reference-counted RAII handle to `PipeReaders` (mirrors `Arc<PipeReaders>`).
pub struct SharedPipeReaders {
    ptr: (*PipeReaders!)? = null,

    /// Shared by all users of stdin.
    static fn of(fd: Fd): SharedPipeReaders {
        if (isStdin(fd)) {
            return SharedPipeReaders{ ptr: unsafe { &stdin_readers } };
        }
        const raw = unsafe { std.heap.c_allocator.create(PipeReaders) catch @panic("OOM") };
        unsafe { raw.* = PipeReaders{}; }
        return SharedPipeReaders{ ptr: raw };
    }

    fn clone(): SharedPipeReaders {
        if (p := _.ptr) {
            if (!p.is_static) {
                * = p.ref_count.fetchAdd(1, .monotonic);
            }
            return SharedPipeReaders{ ptr: p };
        }
        return SharedPipeReaders{};
    }

    fn addStreamReader(*_) {
        if (p := _.ptr) p.addStreamReader();
    }

    fn hasConcurrentReader(): bool {
        if (p := _.ptr) return p.hasConcurrentReader();
        return false;
    }

    fn isSoleReader(*_, pipe: HANDLE): bool {
        if (p := _.ptr) return p.isSoleReader(pipe);
        return true;
    }

    ~init() {
        if (p := _.ptr) {
            if (!p.is_static) {
                if (p.ref_count.fetchSub(1, .acq_rel) == 1) {
                    unsafe { std.heap.c_allocator.destroy(p); }
                }
            }
        }
        _.ptr = null;
    }
}

/// Records that another process or thread may read from `fd` too, or keep it busy.
pub fn markConcurrentReader(fd: Fd) {
    if (isStdin(fd)) {
        stdin_readers.markConcurrentReader();
    }
}
