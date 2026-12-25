// Source: bun-v1.5.0 src/sys/windows/named_pipe.rs | Eco: decouple
//! Windows serializes calls on a synchronous handle, so most of these functions block behind a pending read.

import sync_io from "./sync_io.cp";

pub type BOOL = i32;
pub type DWORD = u32;
pub type ULONG = u32;
pub type NTSTATUS = i32;
pub type HANDLE = *!?;
pub type IO_STATUS_BLOCK = sync_io.IO_STATUS_BLOCK;
pub type Win32Error = sync_io.Win32Error;
pub type OwnedHandle = sync_io.OwnedHandle;
pub type HandleResult = sync_io.HandleResult;
pub type Context = sync_io.Context;
pub type Interrupt = sync_io.Interrupt;

/// A remote pipe rejects longer writes and discards the excess bytes of longer reads.
pub const MAX_REMOTE_TRANSFER_LEN: usize = sync_io.MAX_REMOTE_TRANSFER_LEN;

const WAIT_OBJECT_0: DWORD = 0;
const FILE_READ_DATA: ULONG = 0x1;
const FILE_WRITE_DATA: ULONG = 0x2;
const FILE_READ_ATTRIBUTES: DWORD = 0x0080;
const FILE_WRITE_ATTRIBUTES: DWORD = 0x0100;
const GENERIC_READ: DWORD = 0x8000_0000;
const GENERIC_WRITE: DWORD = 0x4000_0000;
const OPEN_EXISTING: DWORD = 3;
const FILE_FLAG_OVERLAPPED: DWORD = 0x4000_0000;
const FILE_FLAG_FIRST_PIPE_INSTANCE: DWORD = 0x0008_0000;
const PIPE_ACCESS_DUPLEX: DWORD = 0x0000_0003;
const PIPE_TYPE_BYTE: DWORD = 0;
const PIPE_UNLIMITED_INSTANCES: DWORD = 255;
const PIPE_BUFFER_SIZE: DWORD = 64 * 1024;
const FILE_PIPE_QUEUE_OPERATION: ULONG = 0;
const FILE_REMOTE_DEVICE: ULONG = 0x0000_0010;
const FSCTL_PIPE_PEEK: ULONG = 0x0011_400C;
const FILE_ACCESS_INFORMATION_CLASS: ULONG = 8;
const FILE_PIPE_INFORMATION_CLASS: ULONG = 23;
const FILE_FS_DEVICE_INFORMATION_CLASS: ULONG = 4;
const TOKEN_IS_APP_CONTAINER: DWORD = 29;
const WSAENOTSOCK: DWORD = 10038;

const STATUS_ACCESS_DENIED: NTSTATUS = @bitCast(@as(u32, 0xC000_0022));

@c pub struct FILE_PIPE_INFORMATION {
    read_mode: ULONG = 0,
    completion_mode: ULONG = 0,
}

@c pub struct FILE_ACCESS_INFORMATION {
    access_flags: ULONG = 0,
}

@c pub struct FILE_FS_DEVICE_INFORMATION {
    device_type: ULONG = 0,
    characteristics: ULONG = 0,
}

@c {
    fn WaitForSingleObject(hHandle: HANDLE, dwMilliseconds: DWORD): DWORD;
    fn GetNamedPipeClientProcessId(Pipe: HANDLE, ClientProcessId: *ULONG!): BOOL;
    fn GetNamedPipeServerProcessId(Pipe: HANDLE, ServerProcessId: *ULONG!): BOOL;
    fn GetAppContainerNamedObjectPath(
        Token: HANDLE,
        AppContainerSid: *!?,
        ObjectPathLength: ULONG,
        ObjectPath: ([*]u16!)?,
        ReturnLength: *ULONG!,
    ): BOOL;
    fn ProcessIdToSessionId(dwProcessId: DWORD, pSessionId: *DWORD!): BOOL;
    fn GetCurrentProcessId(): DWORD;
    fn CreateNamedPipeW(
        lpName: [*:0]const u16!,
        dwOpenMode: DWORD,
        dwPipeMode: DWORD,
        nMaxInstances: DWORD,
        nOutBufferSize: DWORD,
        nInBufferSize: DWORD,
        nDefaultTimeOut: DWORD,
        lpSecurityAttributes: *!?,
    ): HANDLE;
    fn CreateFileW(
        lpFileName: [*:0]const u16!,
        dwDesiredAccess: DWORD,
        dwShareMode: DWORD,
        lpSecurityAttributes: *!?,
        dwCreationDisposition: DWORD,
        dwFlagsAndAttributes: DWORD,
        hTemplateFile: HANDLE,
    ): HANDLE;
    fn GetFileType(hFile: HANDLE): DWORD;
    fn GetTokenInformation(
        TokenHandle: HANDLE,
        TokenInformationClass: DWORD,
        TokenInformation: *!?,
        TokenInformationLength: DWORD,
        ReturnLength: *DWORD!,
    ): BOOL;
    fn SetLastError(dwErrCode: DWORD);
    fn NtQueryInformationFile(
        FileHandle: HANDLE,
        IoStatusBlock: *IO_STATUS_BLOCK!,
        FileInformation: *!?,
        Length: ULONG,
        FileInformationClass: ULONG,
    ): NTSTATUS;
    fn NtSetInformationFile(
        FileHandle: HANDLE,
        IoStatusBlock: *IO_STATUS_BLOCK!,
        FileInformation: *!?,
        Length: ULONG,
        FileInformationClass: ULONG,
    ): NTSTATUS;
    fn NtQueryVolumeInformationFile(
        FileHandle: HANDLE,
        IoStatusBlock: *IO_STATUS_BLOCK!,
        FsInformation: *!?,
        Length: ULONG,
        FsInformationClass: ULONG,
    ): NTSTATUS;
    fn NtFsControlFile(
        FileHandle: HANDLE,
        Event: HANDLE,
        ApcRoutine: *!?,
        ApcContext: *!?,
        IoStatusBlock: *IO_STATUS_BLOCK!,
        FsControlCode: ULONG,
        InputBuffer: *!?,
        InputBufferLength: ULONG,
        OutputBuffer: *!?,
        OutputBufferLength: ULONG,
    ): NTSTATUS;
}

let empty_u8: [0]u8 = undefined;
let empty_u16: [0]u16 = undefined;

/// Owned byte buffer with spare capacity and deterministic `~init()` RAII release.
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedBytes { return OwnedBytes{}; }

    static fn withCapacity(cap: usize): OwnedBytes {
        if (cap == 0) return OwnedBytes{};
        const buf = unsafe { std.heap.c_allocator.alloc(u8, cap) catch @panic("OOM") };
        return OwnedBytes{ ptr: buf.ptr, len_val: 0, cap_val: cap };
    }

    fn len(): usize { return _.len_val; }
    fn capacity(): usize { return _.cap_val; }
    fn spareLen(): usize { return _.cap_val - _.len_val; }

    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return empty_u8[0..0];
    }

    fn sparePtr(*_): *!? {
        if (p := _.ptr) return unsafe { @ptrCast(p + _.len_val) };
        return null;
    }

    fn commitSpare(*_, extra: usize) {
        const next = _.len_val + extra;
        if (next <= _.cap_val) {
            _.len_val = next;
        } else {
            _.len_val = _.cap_val;
        }
    }

    fn appendSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        const needed = _.len_val + data.len;
        if (needed > _.cap_val) {
            const new_cap = @max(needed, _.cap_val * 2);
            const buf = unsafe { std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM") };
            if (p := _.ptr) {
                if (_.len_val > 0) @memcpy(buf[0.._.len_val], unsafe { p[0.._.len_val] });
                if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            }
            _.ptr = buf.ptr;
            _.cap_val = new_cap;
        }
        if (p := _.ptr) {
            @memcpy(unsafe { p[_.len_val..needed] }, data);
            _.len_val = needed;
        }
    }

    ~init() {
        if (p := _.ptr) {
            if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

/// Owned UTF-16 buffer with deterministic `~init()` RAII release.
struct OwnedWide {
    ptr: ([*]u16!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedWide { return OwnedWide{}; }

    fn len(): usize { return _.len_val; }

    fn slice(): []const u16 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return empty_u16[0..0];
    }

    fn allocZeroed(*_, n: usize) {
        if (_.cap_val > 0) {
            if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
        if (n == 0) return;
        const buf = unsafe { std.heap.c_allocator.alloc(u16, n) catch @panic("OOM") };
        @memset(buf, 0);
        _.ptr = buf.ptr;
        _.len_val = n;
        _.cap_val = n;
    }

    fn truncate(*_, n: usize) {
        if (n < _.len_val) _.len_val = n;
    }

    fn appendSlice(*_, data: []const u16) {
        if (data.len == 0) return;
        const needed = _.len_val + data.len;
        if (needed > _.cap_val) {
            const new_cap = @max(needed, _.cap_val * 2);
            const buf = unsafe { std.heap.c_allocator.alloc(u16, new_cap) catch @panic("OOM") };
            if (p := _.ptr) {
                if (_.len_val > 0) @memcpy(buf[0.._.len_val], unsafe { p[0.._.len_val] });
                if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            }
            _.ptr = buf.ptr;
            _.cap_val = new_cap;
        }
        if (p := _.ptr) {
            @memcpy(unsafe { p[_.len_val..needed] }, data);
            _.len_val = needed;
        }
    }

    ~init() {
        if (p := _.ptr) {
            if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

/// Non-blocking snapshot of whether `handle` has no request in progress.
pub fn isIdle(handle: HANDLE): bool {
    return unsafe { WaitForSingleObject(handle, 0) } == WAIT_OBJECT_0;
}

pub enum Kind: u8 {
    synchronous,
    overlapped,
    /// A socket, for which `GetFileType` also reports `FILE_TYPE_PIPE`, or a client end that the server has disconnected.
    not_a_pipe,
}

fn queryPipeInfo(handle: HANDLE, out: *FILE_PIPE_INFORMATION): NTSTATUS {
    let io = IO_STATUS_BLOCK{};
    const status = unsafe {
        NtQueryInformationFile(
            handle,
            &io,
            @ptrCast(out),
            @sizeOf(FILE_PIPE_INFORMATION),
            FILE_PIPE_INFORMATION_CLASS,
        )
    };
    if (status == sync_io.STATUS_BUFFER_OVERFLOW) return sync_io.STATUS_SUCCESS;
    return status;
}

pub fn kind(handle: HANDLE): Kind {
    let info = FILE_PIPE_INFORMATION{};
    const status = queryPipeInfo(handle, *info);
    if (!sync_io.ntSuccess(status) && status != STATUS_ACCESS_DENIED) {
        return .not_a_pipe;
    }
    const sync_opt = sync_io.isSynchronousHandle(handle);
    if (sync_opt != null && !sync_opt.?) {
        return .overlapped;
    }
    return .synchronous;
}

pub fn isDuplex(handle: HANDLE): bool {
    const READ_WRITE: ULONG = FILE_READ_DATA | FILE_WRITE_DATA;
    let io = IO_STATUS_BLOCK{};
    let info = FILE_ACCESS_INFORMATION{};
    const status = unsafe {
        NtQueryInformationFile(
            handle,
            &io,
            @ptrCast(&info),
            @sizeOf(FILE_ACCESS_INFORMATION),
            FILE_ACCESS_INFORMATION_CLASS,
        )
    };
    if (!sync_io.ntSuccess(status) && status != sync_io.STATUS_BUFFER_OVERFLOW) {
        return false;
    }
    return (info.access_flags & READ_WRITE) == READ_WRITE;
}

pub fn maxTransferLen(handle: HANDLE): usize {
    let io = IO_STATUS_BLOCK{};
    let device = FILE_FS_DEVICE_INFORMATION{};
    const status = unsafe {
        NtQueryVolumeInformationFile(
            handle,
            &io,
            @ptrCast(&device),
            @sizeOf(FILE_FS_DEVICE_INFORMATION),
            FILE_FS_DEVICE_INFORMATION_CLASS,
        )
    };
    if ((sync_io.ntSuccess(status) || status == sync_io.STATUS_BUFFER_OVERFLOW) &&
        (device.characteristics & FILE_REMOTE_DEVICE) != 0)
    {
        return MAX_REMOTE_TRANSFER_LEN;
    }
    return std.math.maxInt(usize);
}

/// Clears `PIPE_NOWAIT`. Returns `STATUS_SUCCESS` on success or an `NTSTATUS` error.
pub fn setBlocking(handle: HANDLE): NTSTATUS {
    let current = FILE_PIPE_INFORMATION{};
    const q_status = queryPipeInfo(handle, *current);
    let info = FILE_PIPE_INFORMATION{
        read_mode: if (sync_io.ntSuccess(q_status)) current.read_mode else 0,
        completion_mode: FILE_PIPE_QUEUE_OPERATION,
    };
    let io = IO_STATUS_BLOCK{};
    return unsafe {
        NtSetInformationFile(
            handle,
            &io,
            @ptrCast(&info),
            @sizeOf(FILE_PIPE_INFORMATION),
            FILE_PIPE_INFORMATION_CLASS,
        )
    };
}

pub struct PeekResult {
    status: NTSTATUS = 0,
    has_data: bool = false,
    available: usize = 0,

    fn isOk(): bool {
        return sync_io.ntSuccess(_.status);
    }
}

/// `has_data == false` (with `isOk()`) if a read would block. An empty message yields `has_data = true, available = 0`.
pub fn peekAvailable(handle: HANDLE): PeekResult {
    let header: [16]u8 = std.mem.zeroes([16]u8);
    let ev_res = sync_io.Event.acquire();
    if (!ev_res.isOk()) {
        return PeekResult{ status: sync_io.STATUS_INSUFFICIENT_RESOURCES };
    }
    let io = sync_io.StatusBlock.newPending();
    let status = unsafe {
        NtFsControlFile(
            handle,
            ev_res.event.raw(),
            null,
            null,
            io.asPtr(),
            FSCTL_PIPE_PEEK,
            null,
            0,
            @ptrCast(&header[0]),
            16,
        )
    };
    if (status == sync_io.STATUS_PENDING) {
        const pair = sync_io.waitForRequest(handle, *io, unsafe { &ev_res.event }, null);
        status = pair.status;
    }
    if (status != sync_io.STATUS_BUFFER_OVERFLOW && !sync_io.ntSuccess(status)) {
        return PeekResult{ status: status };
    }
    const available_len = std.mem.readInt(u32, header[4..8], .little);
    const message_count = std.mem.readInt(u32, header[8..12], .little);
    if (available_len > 0 || message_count > 0) {
        return PeekResult{ status: sync_io.STATUS_SUCCESS, has_data: true, available: @intCast(available_len) };
    }
    return PeekResult{ status: sync_io.STATUS_SUCCESS, has_data: false, available: 0 };
}

fn appendRead(
    handle: HANDLE,
    buffer: *OwnedBytes,
    max_len: usize,
    offset: i64?,
    context: Context,
): NTSTATUS {
    const len = @min(@min(buffer.spareLen(), max_len), sync_io.MAX_COUNT);
    let off_val: i64 = 0;
    let off_ptr: (*const i64!)? = null;
    if (o := offset) {
        off_val = o;
        off_ptr = unsafe { &off_val };
    }
    const pair = sync_io.readRaw(handle, buffer.sparePtr(), @intCast(len), off_ptr, context);
    if (sync_io.ntError(pair.status)) {
        return pair.status;
    }
    buffer.commitSpare(@min(pair.bytes, len));
    return pair.status;
}

/// For a `Kind.synchronous` pipe. Appends up to `max_len` bytes within the capacity of `buffer`.
/// A zero-length read waits for data without consuming it.
pub fn read(handle: HANDLE, buffer: *OwnedBytes, max_len: usize): NTSTATUS {
    return appendRead(handle, buffer, max_len, null, Context.sync());
}

/// `read` for any device. An overlapped device rejects a request without an offset.
pub fn readDevice(
    handle: HANDLE,
    buffer: *OwnedBytes,
    max_len: usize,
    offset: i64?,
    interrupt: *Interrupt,
): NTSTATUS {
    const context = Context.mayBeOverlapped(unsafe { interrupt });
    return appendRead(handle, buffer, max_len, offset, context);
}

pub struct WriteResult {
    status: NTSTATUS = 0,
    written: usize = 0,

    fn isOk(): bool {
        return !sync_io.ntError(_.status);
    }
}

/// For a `Kind.synchronous` pipe. The write may be short.
pub fn write(handle: HANDLE, bytes: []const u8): WriteResult {
    const len = @min(bytes.len, sync_io.MAX_COUNT);
    const pair = sync_io.writeRaw(handle, unsafe { @ptrCast(bytes.ptr) }, @intCast(len), null, Context.sync());
    if (sync_io.ntError(pair.status)) {
        return WriteResult{ status: pair.status };
    }
    return WriteResult{ status: pair.status, written: @min(pair.bytes, len) };
}

/// Creates an overlapped server instance. With `is_first`, fails if a pipe called `name` already exists.
pub fn createInstance(name: [*:0]const u16!, is_first: bool): HandleResult {
    const first_flag: DWORD = if (is_first) FILE_FLAG_FIRST_PIPE_INSTANCE else 0;
    const h = unsafe {
        CreateNamedPipeW(
            name,
            PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | first_flag,
            PIPE_TYPE_BYTE,
            PIPE_UNLIMITED_INSTANCES,
            PIPE_BUFFER_SIZE,
            PIPE_BUFFER_SIZE,
            0,
            null,
        )
    };
    if (!sync_io.isValidHandle(h)) {
        return HandleResult{ err: Win32Error.get() };
    }
    return HandleResult{ handle: OwnedHandle.fromRaw(h) };
}

fn openPipeClient(name: [*:0]const u16!, access: DWORD): HandleResult {
    const h = unsafe {
        CreateFileW(name, access, 0, null, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, null)
    };
    if (!sync_io.isValidHandle(h)) {
        return HandleResult{ err: Win32Error.get() };
    }
    return HandleResult{ handle: OwnedHandle.fromRaw(h) };
}

/// Opens an overlapped client end: duplex, else read-only, else write-only. `PIPE_BUSY` if every instance has a client.
pub fn connect(name: [*:0]const u16!): HandleResult {
    let result = openPipeClient(name, GENERIC_READ | GENERIC_WRITE);
    if (!result.isOk() && result.err.code == sync_io.ERROR_ACCESS_DENIED) {
        result = openPipeClient(name, GENERIC_READ | FILE_WRITE_ATTRIBUTES);
    }
    if (!result.isOk() && result.err.code == sync_io.ERROR_ACCESS_DENIED) {
        result = openPipeClient(name, GENERIC_WRITE | FILE_READ_ATTRIBUTES);
    }
    if (!result.isOk()) {
        return HandleResult{ err: result.err };
    }
    if (unsafe { GetFileType(result.handle.asRaw()) } != sync_io.FILE_TYPE_PIPE) {
        return HandleResult{ err: Win32Error{ code: WSAENOTSOCK } };
    }
    return move result;
}

/// Cached AppContainer check using the process pseudo-token (`-4isize`).
let app_container_state: std.atomic.Value(u8) = std.atomic.Value(u8).init(0);

fn isAppContainer(): bool {
    const cached = app_container_state.load(.acquire);
    if (cached != 0) return cached == 2;
    const token: HANDLE = unsafe { @ptrFromInt(@as(usize, @bitCast(@as(isize, -4)))) };
    let is_ac: DWORD = 0;
    let ret_len: DWORD = 0;
    const ok = unsafe {
        GetTokenInformation(token, TOKEN_IS_APP_CONTAINER, @ptrCast(&is_ac), @sizeOf(DWORD), &ret_len)
    };
    const result = ok != 0 && is_ac != 0;
    app_container_state.store(if (result) 2 else 1, .release);
    return result;
}

fn hasLocalPrefixCaseInsensitive(name: []const u16): bool {
    const prefix = "LOCAL\\";
    if (name.len < prefix.len) return false;
    let i: usize = 0;
    while (i < prefix.len) : (i += 1) {
        const ch = name[i];
        if (ch > 0x7F) return false;
        let b: u8 = @intCast(ch);
        if (b >= 'a' && b <= 'z') b -= 32;
        if (b != prefix[i]) return false;
    }
    return true;
}

/// The name that a `LOCAL\` pipe really has in an AppContainer.
fn qualifyLocalName(name: []const u16): OwnedWide? {
    if (!hasLocalPrefixCaseInsensitive(name) || !isAppContainer()) {
        return null;
    }
    let session_id: DWORD = 0;
    if (unsafe { ProcessIdToSessionId(GetCurrentProcessId(), &session_id) } == 0) {
        return null;
    }
    let obj_path = OwnedWide.init();
    let cap: usize = 256;
    while (true) {
        obj_path.allocZeroed(cap);
        unsafe { SetLastError(0); }
        let len_with_nul: ULONG = 0;
        * = unsafe {
            GetAppContainerNamedObjectPath(null, null, @intCast(cap), obj_path.ptr, &len_with_nul)
        };
        const written: usize = if (len_with_nul > 0) @intCast(len_with_nul - 1) else 0;
        if (written == 0 && Win32Error.get().code != sync_io.ERROR_SUCCESS) {
            return null;
        }
        if (written < cap) {
            obj_path.truncate(written);
            break;
        }
        cap = written + 1;
    }

    let prefix_ascii: [32]u8 = std.mem.zeroes([32]u8);
    const prefix_str = std.fmt.bufPrint(prefix_ascii[0..], "Sessions\\{d}\\", .{session_id}) catch return null;
    let qualified = OwnedWide.init();
    let prefix_w: [32]u16 = std.mem.zeroes([32]u16);
    let i: usize = 0;
    while (i < prefix_str.len) : (i += 1) {
        prefix_w[i] = prefix_str[i];
    }
    qualified.appendSlice(prefix_w[0..prefix_str.len]);
    qualified.appendSlice(obj_path.slice());
    // Append from the backslash of `LOCAL\` (index 5).
    qualified.appendSlice(name[5..]);
    return move qualified;
}

/// Serializes a `FILE_PIPE_WAIT_FOR_BUFFER`. `name` excludes the `\\.\pipe\` prefix.
pub fn buildWaitRequest(name: []const u16, timeout_ns: u64): OwnedBytes {
    const qualified = qualifyLocalName(name);
    const effective = if (qualified != null) qualified.?.slice() else name;
    // Only a negative value is a relative time.
    const ticks_u64: u64 = timeout_ns / 100;
    const timeout_ticks: i64 = -1 - @as(i64, @intCast(@min(ticks_u64, @as(u64, std.math.maxInt(i64)))));
    const name_byte_len: usize = effective.len * 2;
    const name_len_u32: u32 = @intCast(name_byte_len);

    let out = OwnedBytes.withCapacity(14 + name_byte_len);
    let header: [14]u8 = std.mem.zeroes([14]u8);
    std.mem.writeInt(i64, header[0..8], timeout_ticks, .little);
    std.mem.writeInt(u32, header[8..12], name_len_u32, .little);
    header[12] = 1;
    header[13] = 0;
    out.appendSlice(header[0..14]);
    if (effective.len > 0) {
        const raw_bytes: [*]const u8! = unsafe { @ptrCast(effective.ptr) };
        out.appendSlice(unsafe { raw_bytes[0..name_byte_len] });
    }
    return move out;
}

/// The process that opened the other end, or that opened both ends.
pub fn peerProcessId(handle: HANDLE): u32? {
    let id: ULONG = 0;
    if (unsafe { GetNamedPipeClientProcessId(handle, &id) } != 0 && id != unsafe { GetCurrentProcessId() }) {
        return id;
    }
    if (unsafe { GetNamedPipeServerProcessId(handle, &id) } != 0) {
        return id;
    }
    return null;
}
