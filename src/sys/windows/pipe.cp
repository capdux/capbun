// Source: bun-v1.5.0 src/sys/windows/pipe.rs | Eco: decouple
//! Anonymous pipe pairs.

import sync_io from "./sync_io.cp";

pub type HANDLE = *!?;
pub type NTSTATUS = i32;
pub type IO_STATUS_BLOCK = sync_io.IO_STATUS_BLOCK;
pub type Win32Error = sync_io.Win32Error;
pub type OwnedHandle = sync_io.OwnedHandle;
pub type HandleResult = sync_io.HandleResult;

const PIPE_QUOTA: u32 = 64 * 1024;
const GENERIC_READ: u32 = 0x8000_0000;
const GENERIC_WRITE: u32 = 0x4000_0000;
const FILE_READ_ATTRIBUTES: u32 = 0x0080;
const FILE_WRITE_ATTRIBUTES: u32 = 0x0100;
const SYNCHRONIZE: u32 = 0x0010_0000;
const FILE_SHARE_READ: u32 = 0x0000_0001;
const FILE_SHARE_WRITE: u32 = 0x0000_0002;
const FILE_CREATE: u32 = 0x0000_0002;
const FILE_SYNCHRONOUS_IO_NONALERT: u32 = 0x0000_0020;
const FILE_NON_DIRECTORY_FILE: u32 = 0x0000_0040;
const FILE_PIPE_BYTE_STREAM_TYPE: u32 = 0x0000_0000;
const FILE_PIPE_BYTE_STREAM_MODE: u32 = 0x0000_0000;
const FILE_PIPE_QUEUE_OPERATION: u32 = 0x0000_0000;
const OBJ_CASE_INSENSITIVE: u32 = 0x0000_0040;

const READ_ACCESS: u32 = GENERIC_READ | FILE_WRITE_ATTRIBUTES | SYNCHRONIZE;
const WRITE_ACCESS: u32 = GENERIC_WRITE | FILE_READ_ATTRIBUTES | SYNCHRONIZE;

@c pub struct UNICODE_STRING {
    length: u16 = 0,
    maximum_length: u16 = 0,
    buffer: ([*]u16!)? = null,
}

@c pub struct OBJECT_ATTRIBUTES {
    length: u32 = 0,
    root_directory: HANDLE = null,
    object_name: (*UNICODE_STRING!)? = null,
    attributes: u32 = 0,
    security_descriptor: *!? = null,
    security_quality_of_service: *!? = null,
}

@c {
    fn NtOpenFile(
        FileHandle: *HANDLE!,
        DesiredAccess: u32,
        ObjectAttributes: *const OBJECT_ATTRIBUTES!,
        IoStatusBlock: *IO_STATUS_BLOCK!,
        ShareAccess: u32,
        OpenOptions: u32,
    ): NTSTATUS;
    fn NtCreateNamedPipeFile(
        FileHandle: *HANDLE!,
        DesiredAccess: u32,
        ObjectAttributes: *const OBJECT_ATTRIBUTES!,
        IoStatusBlock: *IO_STATUS_BLOCK!,
        ShareAccess: u32,
        CreateDisposition: u32,
        CreateOptions: u32,
        NamedPipeType: u32,
        ReadMode: u32,
        CompletionMode: u32,
        MaximumInstances: u32,
        InboundQuota: u32,
        OutboundQuota: u32,
        DefaultTimeout: (*const i64!)?,
    ): NTSTATUS;
}

pub enum PipeMode: u8 {
    overlapped,
    synchronous,

    fn createOptions(): u32 {
        return switch (_) {
            .overlapped => 0,
            .synchronous => FILE_SYNCHRONOUS_IO_NONALERT,
        };
    }
}

pub enum PipeDirection: u8 {
    /// From `theirs` to `ours`.
    inbound,
    /// From `ours` to `theirs`.
    outbound,
    duplex,
}

/// Neither handle is inheritable. `ours` is the server end.
pub struct PipePair {
    ours: OwnedHandle = OwnedHandle{},
    theirs: OwnedHandle = OwnedHandle{},
}

pub struct PipePairResult {
    pair: PipePair = PipePair{},
    err: Win32Error = Win32Error{},

    fn isOk(): bool {
        return _.err.isOk() && sync_io.isValidHandle(_.pair.ours.asRaw()) && sync_io.isValidHandle(_.pair.theirs.asRaw());
    }
}

const NAMED_PIPE_DEVICE_W: [18]u16 = [
    '\\', 'D', 'e', 'v', 'i', 'c', 'e', '\\',
    'N', 'a', 'm', 'e', 'd', 'P', 'i', 'p', 'e', '\\',
];

fn makeObjectAttributes(root: HANDLE, name: *UNICODE_STRING!): OBJECT_ATTRIBUTES {
    return OBJECT_ATTRIBUTES{
        length: @sizeOf(OBJECT_ATTRIBUTES),
        root_directory: root,
        object_name: name,
        attributes: OBJ_CASE_INSENSITIVE,
        security_descriptor: null,
        security_quality_of_service: null,
    };
}

fn openFileWithName(root: HANDLE, name_slice: []const u16, access: u32, options: u32): HandleResult {
    let io = IO_STATUS_BLOCK{};
    let handle: HANDLE = null;
    const byte_len: u16 = @intCast(name_slice.len * 2);
    let unicode_name = UNICODE_STRING{
        length: byte_len,
        maximum_length: byte_len,
        buffer: if (name_slice.len > 0) unsafe { @constCast(name_slice.ptr) } else null,
    };
    const attrs = makeObjectAttributes(root, unsafe { &unicode_name });
    const share = FILE_SHARE_READ | FILE_SHARE_WRITE;
    // SAFETY: the pointers are valid for the call.
    const status = unsafe { NtOpenFile(&handle, access, &attrs, &io, share, options) };
    if (!sync_io.ntSuccess(status)) {
        return HandleResult{ err: Win32Error.fromNtStatus(status) };
    }
    return HandleResult{ handle: OwnedHandle.fromRaw(handle) };
}

pub fn openPipeFileSystem(mode: PipeMode): HandleResult {
    const access = GENERIC_READ | SYNCHRONIZE;
    return openFileWithName(null, NAMED_PIPE_DEVICE_W[0..], access, mode.createOptions());
}

pub fn createPipePair(
    our_mode: PipeMode,
    their_mode: PipeMode,
    direction: PipeDirection,
): PipePairResult {
    // The server's share access determines the access that the client can request.
    let our_access: u32 = READ_ACCESS;
    let their_access: u32 = WRITE_ACCESS;
    let share: u32 = FILE_SHARE_WRITE;
    if (direction == .outbound) {
        our_access = WRITE_ACCESS;
        their_access = READ_ACCESS;
        share = FILE_SHARE_READ;
    } else if (direction == .duplex) {
        our_access = READ_ACCESS | WRITE_ACCESS;
        their_access = READ_ACCESS | WRITE_ACCESS;
        share = FILE_SHARE_READ | FILE_SHARE_WRITE;
    }

    let root_res = openPipeFileSystem(.synchronous);
    if (!root_res.isOk()) {
        return PipePairResult{ err: root_res.err };
    }

    let io = IO_STATUS_BLOCK{};
    let server_raw: HANDLE = null;
    let empty_name = UNICODE_STRING{};
    const server_attrs = makeObjectAttributes(root_res.handle.asRaw(), unsafe { &empty_name });
    // Required, but only used to wait for an instance by name. 50 ms is the `CreateNamedPipeW` default.
    const default_timeout: i64 = -500_000;
    // SAFETY: the pointers are valid for the call.
    const server_status = unsafe {
        NtCreateNamedPipeFile(
            &server_raw,
            our_access,
            &server_attrs,
            &io,
            share,
            FILE_CREATE,
            our_mode.createOptions(),
            FILE_PIPE_BYTE_STREAM_TYPE,
            FILE_PIPE_BYTE_STREAM_MODE,
            FILE_PIPE_QUEUE_OPERATION,
            1,
            PIPE_QUOTA,
            PIPE_QUOTA,
            &default_timeout,
        )
    };
    if (!sync_io.ntSuccess(server_status)) {
        return PipePairResult{ err: Win32Error.fromNtStatus(server_status) };
    }
    let server = OwnedHandle.fromRaw(server_raw);

    let empty_slice: [0]u16 = undefined;
    let client_res = openFileWithName(
        server.asRaw(),
        empty_slice[0..0],
        their_access,
        FILE_NON_DIRECTORY_FILE | their_mode.createOptions(),
    );
    if (!client_res.isOk()) {
        return PipePairResult{ err: client_res.err };
    }

    return PipePairResult{
        pair: PipePair{
            ours: move server,
            theirs: move client_res.handle,
        },
    };
}
