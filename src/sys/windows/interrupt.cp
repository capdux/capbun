// Source: bun-v1.5.0 src/sys/windows/interrupt.rs | Eco: decouple
//! Ends the blocking I/O of another thread.

pub type BOOL = i32;
pub type DWORD = u32;
pub type HANDLE = *!?;

const FALSE: BOOL = 0;
const INFINITE: DWORD = 0xFFFF_FFFF;
const THREAD_TERMINATE: DWORD = 1;

@c pub struct IO_STATUS_BLOCK {
    status_or_pointer: usize = 0,
    information: usize = 0,
}

@c {
    fn CancelSynchronousIo(hThread: HANDLE): BOOL;
    fn OpenThread(dwDesiredAccess: DWORD, bInheritHandle: BOOL, dwThreadId: DWORD): HANDLE;
    fn CancelIoEx(hFile: HANDLE, lpOverlapped: *!?): BOOL;
    fn GetCurrentThreadId(): DWORD;
    fn CloseHandle(hObject: HANDLE): BOOL;
    fn WaitForSingleObject(hHandle: HANDLE, dwMilliseconds: DWORD): DWORD;
}

fn invalidHandleValue(): HANDLE {
    return unsafe { @ptrFromInt(@as(usize, @bitCast(@as(isize, -1)))) };
}

fn isValidHandle(h: HANDLE): bool {
    return h != null && h != invalidHandleValue();
}

/// RAII owner for a Win32 `HANDLE`; closes deterministically in `~init()`.
pub struct OwnedHandle {
    raw: HANDLE = null,

    static fn fromRaw(handle: HANDLE): OwnedHandle? {
        if (!isValidHandle(handle)) return null;
        return OwnedHandle{ raw: handle };
    }

    fn asRaw(): HANDLE {
        return _.raw;
    }

    ~init() {
        if (isValidHandle(_.raw)) {
            * = unsafe { CloseHandle(_.raw) };
        }
        _.raw = null;
    }
}

/// Borrowed handle to a Win32 kernel event object.
pub struct Event {
    handle: HANDLE = null,

    static fn fromRaw(handle: HANDLE): Event {
        return Event{ handle: handle };
    }

    fn wait() {
        if (isValidHandle(_.handle)) {
            * = unsafe { WaitForSingleObject(_.handle, INFINITE) };
        }
    }
}

/// A request on an overlapped handle, which `CancelSynchronousIo` does not end.
pub struct PendingRequest {
    file: usize = 0,
    status: usize = 0,

    static fn init(file: HANDLE, status: *IO_STATUS_BLOCK!): PendingRequest {
        const file_addr: usize = if (p := file) unsafe { @intFromPtr(p) } else 0;
        const status_addr: usize = unsafe { @intFromPtr(status) };
        return PendingRequest{
            file: file_addr,
            status: status_addr,
        };
    }

    fn cancel() {
        if (_.file == 0) return;
        // SAFETY: `CancelIoEx` only compares the address of the request, and accepts any handle value.
        unsafe {
            const file_h: HANDLE = @ptrFromInt(_.file);
            const status_p: *!? = if (_.status != 0) @ptrFromInt(_.status) else null;
            * = CancelIoEx(file_h, status_p);
        }
    }
}

struct State {
    is_set: bool = false,
    /// The thread in `run`.
    thread_id: DWORD? = null,
    pending_request: PendingRequest? = null,
}

/// Coordinates interrupting blocking synchronous or overlapped I/O on another thread.
pub struct Interrupt {
    mutex: std.Thread.Mutex = .{},
    state: State = State{},

    static fn init(): Interrupt {
        return Interrupt{};
    }

    /// Returns `null` if the interrupt was set before `io` started.
    fn run(*_, comptime R: type, io_fn: fn () R): R? {
        _.mutex.lock();
        if (_.state.is_set) {
            _.mutex.unlock();
            return null;
        }
        _.state.thread_id = unsafe { GetCurrentThreadId() };
        _.mutex.unlock();

        const result = io_fn();

        _.mutex.lock();
        _.state.thread_id = null;
        _.mutex.unlock();
        return result;
    }

    fn isSet(*_): bool {
        _.mutex.lock();
        defer _.mutex.unlock();
        return _.state.is_set;
    }

    /// Returns `true` once the thread has left `run`. The lock keeps it from starting unrelated I/O meanwhile.
    fn tryEnd(*_): bool {
        _.mutex.lock();
        defer _.mutex.unlock();
        _.state.is_set = true;
        const thread_id = if (_.state.thread_id != null) _.state.thread_id.? else return true;
        if (request := _.state.pending_request) {
            request.cancel();
        } else if (thread := OwnedHandle.fromRaw(unsafe { OpenThread(THREAD_TERMINATE, FALSE, thread_id) })) {
            * = unsafe { CancelSynchronousIo(thread.asRaw()) };
        }
        return false;
    }

    /// The kernel signals `event` when `request` has ended.
    fn waitForRequest(*_, event: Event, request: PendingRequest) {
        _.mutex.lock();
        if (_.state.is_set) {
            request.cancel();
        }
        _.state.pending_request = request;
        _.mutex.unlock();

        event.wait();

        _.mutex.lock();
        _.state.pending_request = null;
        _.mutex.unlock();
    }
}
