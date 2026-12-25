// Source: bun-v1.5.0 src/sys/windows/sync_io.rs | Eco: decouple
//! On a handle that was opened for overlapped I/O a request can outlast the call that starts it,
//! and uses its buffers until it ends.

import iovec from "../iovec.cp";

pub type BOOL = i32;
pub type DWORD = u32;
pub type ULONG = u32;
pub type NTSTATUS = i32;
pub type HANDLE = *!?;
pub type ULONG_PTR = usize;

pub const FALSE: BOOL = 0;
pub const TRUE: BOOL = 1;
pub const INFINITE: DWORD = 0xFFFF_FFFF;
pub const WAIT_OBJECT_0: DWORD = 0;
pub const FILE_TYPE_PIPE: DWORD = 0x0003;
pub const MAX_REMOTE_TRANSFER_LEN: usize = 64 * 1024;
pub const MAX_COUNT: usize = iovec.MAX_COUNT;

pub const ERROR_SUCCESS: DWORD = 0;
pub const ERROR_ACCESS_DENIED: DWORD = 5;
pub const ERROR_BROKEN_PIPE: DWORD = 109;
pub const ERROR_OPERATION_ABORTED: DWORD = 995;
pub const ERROR_IO_PENDING: DWORD = 997;

pub const STATUS_SUCCESS: NTSTATUS = 0;
pub const STATUS_PENDING: NTSTATUS = 0x0000_0103;
pub const STATUS_BUFFER_OVERFLOW: NTSTATUS = @bitCast(@as(u32, 0x8000_0005));
pub const STATUS_INVALID_PARAMETER: NTSTATUS = @bitCast(@as(u32, 0xC000_000D));
pub const STATUS_INSUFFICIENT_RESOURCES: NTSTATUS = @bitCast(@as(u32, 0xC000_009A));

const FILE_SYNCHRONOUS_IO_ALERT: u32 = 0x10;
const FILE_SYNCHRONOUS_IO_NONALERT: u32 = 0x20;
const FILE_MODE_INFORMATION_CLASS: ULONG = 16;
const THREAD_TERMINATE: DWORD = 1;

const STD_INPUT_HANDLE: DWORD = @bitCast(@as(i32, -10));
const STD_OUTPUT_HANDLE: DWORD = @bitCast(@as(i32, -11));
const STD_ERROR_HANDLE: DWORD = @bitCast(@as(i32, -12));

@c pub struct IO_STATUS_BLOCK {
    status: usize = 0,
    information: usize = 0,
}

@c pub struct OVERLAPPED {
    internal: ULONG_PTR = 0,
    internal_high: ULONG_PTR = 0,
    offset: DWORD = 0,
    offset_high: DWORD = 0,
    h_event: HANDLE = null,
}

@c pub struct FILE_MODE_INFORMATION {
    mode: ULONG = 0,
}

@c {
    fn CloseHandle(hObject: HANDLE): BOOL;
    fn CreateEventW(lpEventAttributes: *!?, bManualReset: BOOL, bInitialState: BOOL, lpName: *!?): HANDLE;
    fn WaitForSingleObject(hHandle: HANDLE, dwMilliseconds: DWORD): DWORD;
    fn ReadFile(hFile: HANDLE, lpBuffer: *!?, nNumberOfBytesToRead: DWORD, lpNumberOfBytesRead: *DWORD!, lpOverlapped: (*OVERLAPPED!)?): BOOL;
    fn WriteFile(hFile: HANDLE, lpBuffer: (*const u8!)?, nNumberOfBytesToWrite: DWORD, lpNumberOfBytesWritten: *DWORD!, lpOverlapped: (*OVERLAPPED!)?): BOOL;
    fn GetFileType(hFile: HANDLE): DWORD;
    fn GetLastError(): DWORD;
    fn GetStdHandle(nStdHandle: DWORD): HANDLE;
    fn GetConsoleMode(hConsoleHandle: HANDLE, lpMode: *DWORD!): BOOL;
    fn CancelIoEx(hFile: HANDLE, lpOverlapped: *!?): BOOL;
    fn CancelSynchronousIo(hThread: HANDLE): BOOL;
    fn OpenThread(dwDesiredAccess: DWORD, bInheritHandle: BOOL, dwThreadId: DWORD): HANDLE;
    fn GetCurrentThreadId(): DWORD;
    fn NtReadFile(
        FileHandle: HANDLE,
        Event: HANDLE,
        ApcRoutine: *!?,
        ApcContext: *!?,
        IoStatusBlock: *IO_STATUS_BLOCK!,
        Buffer: *!?,
        Length: ULONG,
        ByteOffset: (*const i64!)?,
        Key: (*const ULONG!)?,
    ): NTSTATUS;
    fn NtWriteFile(
        FileHandle: HANDLE,
        Event: HANDLE,
        ApcRoutine: *!?,
        ApcContext: *!?,
        IoStatusBlock: *IO_STATUS_BLOCK!,
        Buffer: *!?,
        Length: ULONG,
        ByteOffset: (*const i64!)?,
        Key: (*const ULONG!)?,
    ): NTSTATUS;
    fn NtQueryInformationFile(
        FileHandle: HANDLE,
        IoStatusBlock: *IO_STATUS_BLOCK!,
        FileInformation: *!?,
        Length: ULONG,
        FileInformationClass: ULONG,
    ): NTSTATUS;
    fn RtlNtStatusToDosError(Status: NTSTATUS): ULONG;
}

pub fn ntSuccess(status: NTSTATUS): bool {
    return status >= 0;
}

pub fn ntError(status: NTSTATUS): bool {
    return @as(u32, @bitCast(status)) >= 0xC000_0000;
}

pub fn invalidHandleValue(): HANDLE {
    return unsafe { @ptrFromInt(@as(usize, @bitCast(@as(isize, -1)))) };
}

pub fn isValidHandle(h: HANDLE): bool {
    return h != null && h != invalidHandleValue();
}

pub struct Win32Error {
    code: DWORD = 0,

    static fn get(): Win32Error {
        return Win32Error{ code: unsafe { GetLastError() } };
    }

    static fn fromNtStatus(status: NTSTATUS): Win32Error {
        return Win32Error{ code: unsafe { RtlNtStatusToDosError(status) } };
    }

    fn isOk(): bool {
        return _.code == ERROR_SUCCESS;
    }
}

pub fn checkWin32(rc: BOOL): Win32Error? {
    if (rc == 0) return Win32Error.get();
    return null;
}

/// RAII owner for a Win32 `HANDLE`; closes deterministically in `~init()`.
pub struct OwnedHandle {
    raw: HANDLE = null,

    static fn fromRaw(handle: HANDLE): OwnedHandle {
        return OwnedHandle{ raw: handle };
    }

    fn asRaw(): HANDLE {
        return _.raw;
    }

    fn intoRaw(*_): HANDLE {
        const h = _.raw;
        _.raw = null;
        return h;
    }

    ~init() {
        if (isValidHandle(_.raw)) {
            * = unsafe { CloseHandle(_.raw) };
        }
        _.raw = null;
    }
}

pub struct HandleResult {
    handle: OwnedHandle = OwnedHandle{},
    err: Win32Error = Win32Error{},

    fn isOk(): bool {
        return _.err.isOk() && isValidHandle(_.handle.asRaw());
    }
}

/// Manual-reset, not signalled, and without a name.
pub fn createEventW(): HandleResult {
    const h = unsafe { CreateEventW(null, TRUE, FALSE, null) };
    if (!isValidHandle(h)) {
        return HandleResult{ err: Win32Error.get() };
    }
    return HandleResult{ handle: OwnedHandle.fromRaw(h) };
}

/// A thread waits for one request at a time.
@tls let spare_event: HANDLE = null;

pub struct EventResult {
    event: Event = Event{},
    err: Win32Error = Win32Error{},

    fn isOk(): bool {
        return _.err.isOk() && _.event.raw_handle != null;
    }
}

/// RAII event handle recycled through the thread-local `spare_event` slot on `~init()`.
pub struct Event {
    raw_handle: HANDLE = null,

    static fn acquire(): EventResult {
        if (spare_event != null) {
            const h = spare_event;
            spare_event = null;
            return EventResult{ event: Event{ raw_handle: h } };
        }
        let res = createEventW();
        if (!res.isOk()) {
            return EventResult{ err: res.err };
        }
        return EventResult{ event: Event{ raw_handle: res.handle.intoRaw() } };
    }

    fn raw(): HANDLE {
        return _.raw_handle;
    }

    fn wait() {
        // The kernel uses the request's buffers until it signals the event.
        const rc = unsafe { WaitForSingleObject(_.raw_handle, INFINITE) };
        if (rc != WAIT_OBJECT_0) @panic("WaitForSingleObject failed");
    }

    ~init() {
        if (_.raw_handle != null) {
            if (spare_event == null) {
                spare_event = _.raw_handle;
            } else {
                * = unsafe { CloseHandle(_.raw_handle) };
            }
            _.raw_handle = null;
        }
    }
}

/// A request on an overlapped handle, which `CancelSynchronousIo` does not end.
pub struct PendingRequest {
    file_addr: usize = 0,
    status_addr: usize = 0,

    static fn init(file: HANDLE, status: *IO_STATUS_BLOCK!): PendingRequest {
        return PendingRequest{
            file_addr: if (file != null) unsafe { @intFromPtr(file.?) } else 0,
            status_addr: unsafe { @intFromPtr(status) },
        };
    }

    fn cancel() {
        const file: HANDLE = if (_.file_addr != 0) unsafe { @ptrFromInt(_.file_addr) } else null;
        const status: *!? = if (_.status_addr != 0) unsafe { @ptrFromInt(_.status_addr) } else null;
        // SAFETY: `CancelIoEx` only compares the address of the request, and accepts any handle value.
        * = unsafe { CancelIoEx(file, status) };
    }
}

/// Ends the blocking I/O of another thread.
pub struct Interrupt {
    mutex: std.Thread.Mutex = .{},
    is_set_flag: bool = false,
    thread_id: DWORD? = null,
    pending_request: PendingRequest? = null,

    fn isSet(*_): bool {
        _.mutex.lock();
        defer _.mutex.unlock();
        return _.is_set_flag;
    }

    fn tryEnd(*_): bool {
        _.mutex.lock();
        defer _.mutex.unlock();
        _.is_set_flag = true;
        const tid = _.thread_id;
        if (tid == null) return true;
        if (req := _.pending_request) {
            req.cancel();
        } else {
            const raw_thread = unsafe { OpenThread(THREAD_TERMINATE, FALSE, tid.?) };
            if (isValidHandle(raw_thread)) {
                const thread = OwnedHandle.fromRaw(raw_thread);
                * = unsafe { CancelSynchronousIo(thread.asRaw()) };
            }
        }
        return false;
    }

    /// The kernel signals `event` when `request` has ended.
    fn waitForRequest(*_, event: *Event, request: PendingRequest) {
        _.mutex.lock();
        if (_.is_set_flag) {
            request.cancel();
        }
        _.pending_request = request;
        _.mutex.unlock();

        event.wait();

        _.mutex.lock();
        _.pending_request = null;
        _.mutex.unlock();
    }
}

/// What the caller knows about a request.
pub struct Context {
    synchronous: bool = false,
    interrupt_ptr: (*Interrupt!)? = null,

    static fn sync(): Context {
        return Context{ synchronous: true, interrupt_ptr: null };
    }

    static fn mayBeOverlapped(interrupt: (*Interrupt!)?): Context {
        return Context{ synchronous: false, interrupt_ptr: interrupt };
    }

    fn isInterrupted(): bool {
        if (ip := _.interrupt_ptr) {
            return unsafe { ip.isSet() };
        }
        return false;
    }
}

/// An `IO_STATUS_BLOCK` that the kernel writes after the initiating call has returned.
@c pub struct StatusBlock {
    status: std.atomic.Value(usize) = std.atomic.Value(usize).init(0),
    information: std.atomic.Value(usize) = std.atomic.Value(usize).init(0),

    static fn newPending(): StatusBlock {
        let sb = StatusBlock{};
        sb.set(STATUS_PENDING, 0);
        return sb;
    }

    fn asPtr(*_): *IO_STATUS_BLOCK! {
        return unsafe { @ptrCast(_) };
    }

    fn set(*_, status: NTSTATUS, information: usize) {
        _.status.store(@as(usize, @as(u32, @bitCast(status))), .monotonic);
        _.information.store(information, .monotonic);
    }

    /// The kernel writes `status` after `information`.
    fn get(): StatusPair {
        const raw_status: u32 = @truncate(_.status.load(.acquire));
        const status: NTSTATUS = @bitCast(raw_status);
        return StatusPair{
            status: status,
            bytes: _.information.load(.monotonic),
        };
    }
}

pub struct StatusPair {
    status: NTSTATUS = 0,
    bytes: usize = 0,
}

pub struct IoResult {
    bytes: usize = 0,
    err: Win32Error = Win32Error{},

    fn isOk(): bool {
        return _.err.isOk();
    }
}

pub fn waitForRequest(
    handle: HANDLE,
    io: *StatusBlock,
    event: (*Event!)?,
    interrupt: (*Interrupt!)?,
): StatusPair {
    if (ev := event) {
        if (intr := interrupt) {
            unsafe { intr.waitForRequest(ev, PendingRequest.init(handle, io.asPtr())); }
        } else {
            unsafe { ev.wait(); }
        }
    } else {
        // Other code has closed the handle, and its value was reused.
        * = unsafe { WaitForSingleObject(handle, INFINITE) };
    }
    const result = io.get();
    if (result.status == STATUS_PENDING) @panic("request still pending after wait");
    return result;
}

/// Completes a kernel32 overlapped call whose `OVERLAPPED` was initialized with `event`.
pub fn finishOverlapped(overlapped: *OVERLAPPED, rc: BOOL, event: *Event): Win32Error? {
    if (err := checkWin32(rc)) {
        if (err.code != ERROR_IO_PENDING) {
            return err;
        }
        event.wait();
    } else {
        return null;
    }
    const raw_status: u32 = @truncate(overlapped.internal);
    const status: NTSTATUS = @bitCast(raw_status);
    if (ntSuccess(status)) return null;
    return Win32Error.fromNtStatus(status);
}

/// Marks `event.raw()` with low bit 1 so the request does not notify an IOCP.
pub fn overlappedEventHandle(event: *Event): *!? {
    const raw = event.raw();
    if (raw == null) return null;
    const addr = unsafe { @intFromPtr(raw.?) } | 1;
    return unsafe { @ptrFromInt(addr) };
}

fn transferred(pair: StatusPair): IoResult {
    if (ntSuccess(pair.status)) {
        return IoResult{ bytes: pair.bytes };
    }
    return IoResult{ err: Win32Error.fromNtStatus(pair.status) };
}

fn isTtyHandle(handle: HANDLE): bool {
    if (!isValidHandle(handle)) return false;
    let mode: DWORD = 0;
    return unsafe { GetConsoleMode(handle, &mode) } != 0;
}

/// A console is never overlapped, and terminals such as ConEmu hook `ReadFile` and `WriteFile` for it.
fn isConsole(handle: HANDLE): bool {
    if (!isValidHandle(handle)) return false;
    const stdout_h = unsafe { GetStdHandle(STD_OUTPUT_HANDLE) };
    if (handle == stdout_h && isTtyHandle(stdout_h)) return true;
    const stderr_h = unsafe { GetStdHandle(STD_ERROR_HANDLE) };
    if (handle == stderr_h && isTtyHandle(stderr_h)) return true;
    const stdin_h = unsafe { GetStdHandle(STD_INPUT_HANDLE) };
    if (handle == stdin_h && isTtyHandle(stdin_h)) return true;
    return false;
}

/// Blocks behind a request that is in progress if it is.
pub fn isSynchronousHandle(file: HANDLE): bool? {
    let io = IO_STATUS_BLOCK{};
    let info = FILE_MODE_INFORMATION{};
    const status = unsafe {
        NtQueryInformationFile(
            file,
            &io,
            @ptrCast(&info),
            @sizeOf(FILE_MODE_INFORMATION),
            FILE_MODE_INFORMATION_CLASS,
        )
    };
    if (!ntSuccess(status) && status != STATUS_BUFFER_OVERFLOW) {
        return null;
    }
    return (info.mode & (FILE_SYNCHRONOUS_IO_ALERT | FILE_SYNCHRONOUS_IO_NONALERT)) != 0;
}

fn addOffset(base: i64, total: usize): i64 {
    const max_i64: i64 = std.math.maxInt(i64);
    const total_u64: u64 = @intCast(total);
    if (base >= 0) {
        const room: u64 = @intCast(max_i64 - base);
        if (total_u64 >= room) return max_i64;
        return base + @as(i64, @intCast(total_u64));
    }
    const max_add: u64 = @as(u64, @intCast(max_i64)) + @as(u64, @intCast(-(base + 1))) + 1;
    if (total_u64 >= max_add) return max_i64;
    return @intCast(@as(i128, base) + @as(i128, total_u64));
}

/// Issues a single `NtReadFile` request and waits for completion.
pub fn readRaw(
    handle: HANDLE,
    buf: *!?,
    len: ULONG,
    offset: (*const i64!)?,
    context: Context,
): StatusPair {
    let event_opt: Event? = null;
    if (!context.synchronous) {
        let ev_res = Event.acquire();
        if (!ev_res.isOk()) {
            return StatusPair{ status: STATUS_INSUFFICIENT_RESOURCES, bytes: 0 };
        }
        event_opt = move ev_res.event;
    }
    let io = StatusBlock.newPending();
    const ev_handle: HANDLE = if (event_opt != null) event_opt.?.raw() else null;
    // SAFETY: `buf` is writable for `len` bytes, and `io` is live until completion.
    const status = unsafe {
        NtReadFile(handle, ev_handle, null, null, io.asPtr(), buf, len, offset, null)
    };
    if (status != STATUS_PENDING) {
        return StatusPair{ status: status, bytes: io.get().bytes };
    }
    const ev_ptr: (*Event!)? = if (event_opt != null) unsafe { &event_opt.? } else null;
    return waitForRequest(handle, *io, ev_ptr, context.interrupt_ptr);
}

fn issueWriteRaw(
    handle: HANDLE,
    buf: (*const u8!)?,
    len: DWORD,
    offset: (*const i64!)?,
    context: Context,
): StatusPair {
    let event_opt: Event? = null;
    if (!context.synchronous) {
        let ev_res = Event.acquire();
        if (!ev_res.isOk()) {
            return StatusPair{ status: STATUS_INSUFFICIENT_RESOURCES, bytes: 0 };
        }
        event_opt = move ev_res.event;
    }
    let io = StatusBlock.newPending();
    const ev_handle: HANDLE = if (event_opt != null) event_opt.?.raw() else null;
    const raw_buf: *!? = if (buf != null) unsafe { @ptrCast(@constCast(buf.?)) } else null;
    // SAFETY: `buf` is readable for `len` bytes, and `io` is live until completion.
    const status = unsafe {
        NtWriteFile(handle, ev_handle, null, null, io.asPtr(), raw_buf, len, offset, null)
    };
    if (status != STATUS_PENDING) {
        return StatusPair{ status: status, bytes: io.get().bytes };
    }
    const ev_ptr: (*Event!)? = if (event_opt != null) unsafe { &event_opt.? } else null;
    return waitForRequest(handle, *io, ev_ptr, context.interrupt_ptr);
}

/// SAFETY: `buf` is readable for `len` bytes, and `offset` is null or readable.
pub fn writeRaw(
    handle: HANDLE,
    buf: (*const u8!)?,
    len: DWORD,
    offset: (*const i64!)?,
    context: Context,
): StatusPair {
    const result = issueWriteRaw(handle, buf, len, offset, context);
    if (result.status == STATUS_INVALID_PARAMETER &&
        @as(usize, len) > MAX_REMOTE_TRANSFER_LEN &&
        unsafe { GetFileType(handle) } == FILE_TYPE_PIPE)
    {
        return issueWriteRaw(handle, buf, @intCast(MAX_REMOTE_TRANSFER_LEN), offset, context);
    }
    return result;
}

/// `ReadFile`, but the end of a file is `HANDLE_EOF` with or without an offset.
pub fn readv(
    handle: HANDLE,
    vecs: []const iovec.IoVecMut,
    offset: i64?,
    context: Context,
): IoResult {
    const console = isConsole(handle);
    let chunks = iovec.IoVecMut.chunks(vecs);
    let total: usize = 0;
    while (chunk := chunks.next()) {
        let off_val: i64 = 0;
        let off_ptr: (*const i64!)? = null;
        if (o := offset) {
            off_val = addOffset(o, total);
            off_ptr = unsafe { &off_val };
        }
        let step = IoResult{};
        if (context.isInterrupted()) {
            step = IoResult{ err: Win32Error{ code: ERROR_OPERATION_ABORTED } };
        } else if (console) {
            let read_count: DWORD = 0;
            const rc = unsafe { ReadFile(handle, @ptrCast(chunk.base), @intCast(chunk.len), &read_count, null) };
            if (err := checkWin32(rc)) {
                step = IoResult{ err: err };
            } else {
                step = IoResult{ bytes: @intCast(read_count) };
            }
        } else {
            const pair = readRaw(handle, unsafe { @ptrCast(chunk.base) }, @intCast(chunk.len), off_ptr, context);
            if (pair.status == STATUS_BUFFER_OVERFLOW) {
                // A partial message read: the next read returns the remainder.
                step = IoResult{ bytes: pair.bytes };
            } else {
                step = transferred(pair);
            }
        }
        if (step.isOk()) {
            if (step.bytes < chunk.len) return IoResult{ bytes: total + step.bytes };
            total += chunk.len;
        } else {
            if (total > 0) break;
            return step;
        }
    }
    return IoResult{ bytes: total };
}

/// `WriteFile`.
pub fn writev(
    handle: HANDLE,
    vecs: []const iovec.IoVec,
    offset: i64?,
    context: Context,
): IoResult {
    const console = isConsole(handle);
    let chunks = iovec.IoVec.chunks(vecs);
    let total: usize = 0;
    while (chunk := chunks.next()) {
        let off_val: i64 = 0;
        let off_ptr: (*const i64!)? = null;
        if (o := offset) {
            off_val = addOffset(o, total);
            off_ptr = unsafe { &off_val };
        }
        let step = IoResult{};
        if (context.isInterrupted()) {
            step = IoResult{ err: Win32Error{ code: ERROR_OPERATION_ABORTED } };
        } else if (console) {
            let written: DWORD = 0;
            const rc = unsafe { WriteFile(handle, @ptrCast(chunk.base), @intCast(chunk.len), &written, null) };
            if (err := checkWin32(rc)) {
                step = IoResult{ err: err };
            } else {
                step = IoResult{ bytes: @intCast(written) };
            }
        } else {
            step = transferred(writeRaw(handle, unsafe { @ptrCast(chunk.base) }, @intCast(chunk.len), off_ptr, context));
        }
        if (step.isOk()) {
            if (step.bytes < chunk.len) return IoResult{ bytes: total + step.bytes };
            total += chunk.len;
        } else {
            if (total > 0) break;
            return step;
        }
    }
    return IoResult{ bytes: total };
}

/// For the crash handler: the first use of `spare_event` may lock or allocate.
pub fn writeAfterCrash(handle: HANDLE, bytes: []const u8) {
    const sync_opt = isSynchronousHandle(handle);
    if (isConsole(handle) || (sync_opt != null && sync_opt.?)) {
        const vecs: [1]iovec.IoVec = [iovec.IoVec.init(bytes)];
        * = writev(handle, vecs[0..1], null, Context.sync());
        return;
    }
    const ev_res = createEventW();
    if (!ev_res.isOk()) return;
    let io = StatusBlock.newPending();
    const len: DWORD = @intCast(@min(bytes.len, MAX_COUNT));
    const raw_buf: *!? = unsafe { @ptrCast(@constCast(bytes.ptr)) };
    // SAFETY: `bytes` and `io` are live until the event is signaled.
    const status = unsafe {
        NtWriteFile(handle, ev_res.handle.asRaw(), null, null, io.asPtr(), raw_buf, len, null, null)
    };
    if (status == STATUS_PENDING) {
        * = unsafe { WaitForSingleObject(ev_res.handle.asRaw(), INFINITE) };
    }
}
