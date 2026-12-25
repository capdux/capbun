// Source: bun-v1.5.0 src/sys/windows/nt.rs | Eco: decouple

//! Safe wrappers for the ntdll file APIs with deterministic RAII `NtPath` cleanup.

import path_syntax from "../windows_format/path_syntax.cp";

pub type HANDLE = *!?;
pub type NTSTATUS = i32;

pub const STATUS_SUCCESS: NTSTATUS = 0;
pub const STATUS_BUFFER_OVERFLOW: NTSTATUS = @bitCast(@as(u32, 0x8000_0005));
pub const STATUS_NO_MORE_FILES: NTSTATUS = @bitCast(@as(u32, 0x8000_0006));
pub const STATUS_NOT_IMPLEMENTED: NTSTATUS = @bitCast(@as(u32, 0xC000_0002));
pub const STATUS_NO_SUCH_FILE: NTSTATUS = @bitCast(@as(u32, 0xC000_000F));
pub const STATUS_NO_MEMORY: NTSTATUS = @bitCast(@as(u32, 0xC000_0017));
pub const STATUS_NAME_TOO_LONG: NTSTATUS = @bitCast(@as(u32, 0xC000_0106));

pub const ERROR_PATH_NOT_FOUND: u32 = 3;
pub const ERROR_NOT_ENOUGH_MEMORY: u32 = 8;

pub const OBJ_CASE_INSENSITIVE: u32 = 0x0000_0040;
pub const SECURITY_ANONYMOUS: u32 = 0;
pub const FILE_SYNCHRONOUS_IO_ALERT: u32 = 0x10;
pub const FILE_SYNCHRONOUS_IO_NONALERT: u32 = 0x20;
pub const FSCTL_GET_REPARSE_POINT: u32 = 0x0009_00A8;
pub const FSCTL_SET_REPARSE_POINT: u32 = 0x0009_00A4;
pub const FSCTL_PIPE_PEEK: u32 = 0x0011_400C;

pub const LONG_PATH_PREFIX: [4]u16 = ['\\', '\\', '?', '\\'];
let empty_wide_nul: [1]u16 = [0];

pub enum FileInformationClass: u32 {
    FileDirectoryInformation = 1,
    FileBasicInformation = 4,
    FileStandardInformation = 5,
    FileAccessInformation = 8,
    FileDispositionInformation = 13,
    FilePositionInformation = 14,
    FileModeInformation = 16,
    FileAllInformation = 18,
    FileEndOfFileInformation = 20,
    FilePipeInformation = 23,
    FileIdFullDirectoryInformation = 38,
    FileDispositionInformationEx = 64,
    FileStatBasicInformation = 70,
}

pub enum FsInformationClass: u32 {
    FileFsVolumeInformation = 1,
    FileFsSizeInformation = 3,
    FileFsDeviceInformation = 4,
    FileFsAttributeInformation = 5,
}

@c pub struct UNICODE_STRING {
    Length: u16 = 0,
    MaximumLength: u16 = 0,
    Buffer: ([*]u16)? = null,
}

@c pub struct RTL_RELATIVE_NAME_U {
    RelativeName: UNICODE_STRING = UNICODE_STRING{},
    ContainingDirectory: HANDLE = null,
    CurDirRef: *!? = null,
}

@c pub struct OBJECT_ATTRIBUTES {
    Length: u32 = 0,
    RootDirectory: HANDLE = null,
    ObjectName: (*UNICODE_STRING)? = null,
    Attributes: u32 = 0,
    SecurityDescriptor: *!? = null,
    SecurityQualityOfService: *!? = null,
}

@c pub struct SECURITY_QUALITY_OF_SERVICE {
    Length: u32 = 0,
    ImpersonationLevel: u32 = 0,
    ContextTrackingMode: u8 = 0,
    EffectiveOnly: u8 = 0,
}

@c pub struct IO_STATUS_BLOCK {
    Status: NTSTATUS = 0,
    Information: usize = 0,
}

@c pub struct FILE_MODE_INFORMATION {
    Mode: u32 = 0,
}

@c pub struct FILE_STAT_BASIC_INFORMATION {
    FileId: i64 = 0,
    CreationTime: i64 = 0,
    LastAccessTime: i64 = 0,
    LastWriteTime: i64 = 0,
    ChangeTime: i64 = 0,
    AllocationSize: i64 = 0,
    EndOfFile: i64 = 0,
    FileAttributes: u32 = 0,
    ReparseTag: u32 = 0,
    NumberOfLinks: u32 = 0,
    DeviceType: u32 = 0,
    DeviceCharacteristics: u32 = 0,
    Reserved: u32 = 0,
    VolumeSerialNumber: i64 = 0,
    FileId128: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
}

pub @c {
    fn RtlDosPathNameToRelativeNtPathName_U_WithStatus(
        dos_name: [*]const u16,
        nt_name: *UNICODE_STRING,
        part_name: (*([*]u16)?)?,
        relative_name: *RTL_RELATIVE_NAME_U,
    ): NTSTATUS;
    fn RtlReleaseRelativeName(relative_name: *RTL_RELATIVE_NAME_U);
    fn RtlFreeUnicodeString(unicode_string: *UNICODE_STRING);
    fn NtQueryInformationFile(
        file: HANDLE,
        io: *IO_STATUS_BLOCK,
        info: *!?,
        length: u32,
        class_id: u32,
    ): NTSTATUS;
    fn NtQueryVolumeInformationFile(
        file: HANDLE,
        io: *IO_STATUS_BLOCK,
        info: *!?,
        length: u32,
        class_id: u32,
    ): NTSTATUS;
    fn NtQueryDirectoryFile(
        dir: HANDLE,
        event: HANDLE,
        apc_routine: *!?,
        apc_ctx: *!?,
        io: *IO_STATUS_BLOCK,
        info: *!?,
        length: u32,
        class_id: u32,
        return_single_entry: u8,
        file_name: (*UNICODE_STRING)?,
        restart_scan: u8,
    ): NTSTATUS;
    fn NtSetInformationFile(
        file: HANDLE,
        io: *IO_STATUS_BLOCK,
        info: *!?,
        length: u32,
        class_id: u32,
    ): NTSTATUS;
    fn NtFsControlFile(
        file: HANDLE,
        event: HANDLE,
        apc_routine: *!?,
        apc_ctx: *!?,
        io: *IO_STATUS_BLOCK,
        code: u32,
        input: *!?,
        input_len: u32,
        output: *!?,
        output_len: u32,
    ): NTSTATUS;
    fn GetModuleHandleW(name: [*]const u16): HANDLE;
    fn GetProcAddress(module: HANDLE, proc_name: [*:0]const u8): *!?;
}

pub fn ntSuccess(status: NTSTATUS): bool {
    return status >= 0;
}

/// Builds a `UNICODE_STRING` view over `text`, failing with `STATUS_NAME_TOO_LONG` if > 65535 bytes.
pub fn toUnicodeString(text: []const u16): UNICODE_STRING? {
    const byte_len = text.len * 2;
    if (byte_len > 65535) return null;
    if (text.len == 0) {
        return UNICODE_STRING{
            Length: 0,
            MaximumLength: 2,
            Buffer: &empty_wide_nul,
        };
    }
    const len_u16: u16 = @intCast(byte_len);
    return UNICODE_STRING{
        Length: len_u16,
        MaximumLength: len_u16,
        Buffer: unsafe { @constCast(text.ptr) },
    };
}

/// What is opened or created by NT object APIs.
pub union(enum) Object {
    Named: struct { root: HANDLE, name: []const u16 },
    UnnamedPipe: HANDLE,
}

pub fn withObjectAttributes(
    obj: Object,
    ctx: *!?,
    call: *const fn (*!?, *OBJECT_ATTRIBUTES): NTSTATUS,
): NTSTATUS {
    let root: HANDLE = null;
    let name = UNICODE_STRING{};
    switch (obj) {
        .Named n => {
            root = n.root;
            name = toUnicodeString(n.name) ?? return STATUS_NAME_TOO_LONG;
        },
        .UnnamedPipe r => {
            root = r;
        },
    }
    let attrs = OBJECT_ATTRIBUTES{
        Length: @sizeOf(OBJECT_ATTRIBUTES),
        RootDirectory: root,
        ObjectName: &name,
        Attributes: OBJ_CASE_INSENSITIVE,
        SecurityDescriptor: null,
        SecurityQualityOfService: null,
    };
    return unsafe { call(ctx, &attrs) };
}

pub fn withFileObjectAttributes(
    root: HANDLE,
    name: []const u16,
    ctx: *!?,
    call: *const fn (*!?, *OBJECT_ATTRIBUTES): NTSTATUS,
): NTSTATUS {
    let qos = SECURITY_QUALITY_OF_SERVICE{
        Length: @sizeOf(SECURITY_QUALITY_OF_SERVICE),
        ImpersonationLevel: SECURITY_ANONYMOUS,
        ContextTrackingMode: 0,
        EffectiveOnly: 0,
    };
    let ustr = toUnicodeString(name) ?? return STATUS_NAME_TOO_LONG;
    let attrs = OBJECT_ATTRIBUTES{
        Length: @sizeOf(OBJECT_ATTRIBUTES),
        RootDirectory: root,
        ObjectName: &ustr,
        Attributes: OBJ_CASE_INSENSITIVE,
        SecurityDescriptor: null,
        SecurityQualityOfService: if (!path_syntax.isDeviceName(name)) unsafe { @ptrCast(&qos) } else null,
    };
    return unsafe { call(ctx, &attrs) };
}

/// Owned UTF-16 buffer for verbatim NT paths (`\??\...`).
pub struct OwnedWideBuf {
    ptr: ([*]u16)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn fromCopy(src: []const u16): OwnedWideBuf {
        if (src.len == 0) return OwnedWideBuf{};
        let out = OwnedWideBuf{};
        const buf = unsafe { std.heap.c_allocator.alloc(u16, src.len) catch @panic("OOM") };
        unsafe { @memcpy(buf, src); }
        out.ptr = buf.ptr;
        out.len_val = src.len;
        out.cap_val = src.len;
        return move out;
    }

    fn slice(): []const u16 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }

    fn deinit(*_) {
        if (p := _.ptr) {
            if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }

    ~init() { _.deinit(); }
}

pub struct RootAndName {
    root: HANDLE,
    name: []const u16,
}

fn wideSliceOf(s: UNICODE_STRING): []const u16 {
    if (p := s.Buffer) {
        return unsafe { p[0..@as(usize, s.Length) / 2] };
    }
    return [];
}

/// A Win32 path converted to an NT path with deterministic RAII cleanup of ntdll allocations.
pub struct NtPath {
    is_resolved: bool = false,
    verbatim: OwnedWideBuf = OwnedWideBuf{},
    full_name_str: UNICODE_STRING = UNICODE_STRING{},
    relative: RTL_RELATIVE_NAME_U = RTL_RELATIVE_NAME_U{},
    err_code: u32 = 0,

    /// Converts Win32 path `buf[0..len]` (caller guarantees `buf.len > len` for NUL termination).
    static fn init(buf: []u16, len: usize): NtPath {
        if (len > LONG_PATH_PREFIX.len && std.mem.eql(u16, buf[0..4], LONG_PATH_PREFIX[0..4])) {
            let owned = OwnedWideBuf.fromCopy(buf[0..len]);
            if (p := owned.ptr) {
                let mp = p;
                unsafe { mp[1] = '?'; }
            }
            return NtPath{ is_resolved: false, verbatim: move owned };
        }
        buf[len] = 0;
        let full_name = UNICODE_STRING{};
        let rel = RTL_RELATIVE_NAME_U{};
        const status = unsafe {
            RtlDosPathNameToRelativeNtPathName_U_WithStatus(buf.ptr, &full_name, null, &rel)
        };
        if (status == STATUS_SUCCESS) {
            return NtPath{ is_resolved: true, full_name_str: full_name, relative: rel };
        }
        const code: u32 = if (status == STATUS_NO_MEMORY) ERROR_NOT_ENOUGH_MEMORY else ERROR_PATH_NOT_FOUND;
        return NtPath{ err_code: code };
    }

    fn isOk(): bool { return _.err_code == 0; }

    fn fullName(): []const u16 {
        if (!_.is_resolved) return _.verbatim.slice();
        return wideSliceOf(_.full_name_str);
    }

    fn rootAndName(): RootAndName {
        if (_.is_resolved && _.relative.RelativeName.Length > 0) {
            return RootAndName{
                root: _.relative.ContainingDirectory,
                name: wideSliceOf(_.relative.RelativeName),
            };
        }
        return RootAndName{ root: null, name: _.fullName() };
    }

    ~init() {
        if (_.is_resolved) {
            unsafe {
                RtlReleaseRelativeName(&_.relative);
                RtlFreeUnicodeString(&_.full_name_str);
            }
            _.is_resolved = false;
        }
        _.verbatim.deinit();
    }
}

pub struct FsControlResult {
    status: NTSTATUS,
    written: usize,
}

/// Queries raw file information into caller-provided `out` buffer for `info_class`.
pub fn queryFileInfoRaw(file: HANDLE, out: []u8, info_class: FileInformationClass): NTSTATUS {
    let io = IO_STATUS_BLOCK{};
    const status = unsafe {
        NtQueryInformationFile(file, &io, @ptrCast(out.ptr), @intCast(out.len), @intFromEnum(info_class))
    };
    return if (status == STATUS_BUFFER_OVERFLOW) STATUS_SUCCESS else status;
}

/// Checks whether `file` was opened for synchronous I/O.
pub fn isSynchronous(file: HANDLE): bool? {
    let info = FILE_MODE_INFORMATION{};
    let io = IO_STATUS_BLOCK{};
    const status = unsafe {
        NtQueryInformationFile(
            file,
            &io,
            @ptrCast(&info),
            @sizeOf(FILE_MODE_INFORMATION),
            @intFromEnum(FileInformationClass.FileModeInformation),
        )
    };
    if (!ntSuccess(status) && status != STATUS_BUFFER_OVERFLOW) return null;
    return (info.Mode & (FILE_SYNCHRONOUS_IO_ALERT | FILE_SYNCHRONOUS_IO_NONALERT)) != 0;
}

/// Queries raw volume information into caller-provided `out` buffer for `info_class`.
pub fn queryVolumeInfoRaw(file: HANDLE, out: []u8, info_class: FsInformationClass): NTSTATUS {
    let io = IO_STATUS_BLOCK{};
    const status = unsafe {
        NtQueryVolumeInformationFile(file, &io, @ptrCast(out.ptr), @intCast(out.len), @intFromEnum(info_class))
    };
    return if (status == STATUS_BUFFER_OVERFLOW) STATUS_SUCCESS else status;
}

/// Queries the first directory entry matching `pattern`.
pub fn queryDirectoryEntryRaw(dir: HANDLE, pattern: []const u16, out: []u8, info_class: FileInformationClass): NTSTATUS {
    let ustr = toUnicodeString(pattern) ?? return STATUS_NAME_TOO_LONG;
    let io = IO_STATUS_BLOCK{};
    const status = unsafe {
        NtQueryDirectoryFile(dir, null, null, null, &io, @ptrCast(out.ptr), @intCast(out.len), @intFromEnum(info_class), 1, &ustr, 1)
    };
    if (status == STATUS_NO_MORE_FILES) return STATUS_NO_SUCH_FILE;
    if (status == STATUS_BUFFER_OVERFLOW) return STATUS_NAME_TOO_LONG;
    return status;
}

/// Probes whether `NtQueryInformationByName` (and `FileStatBasicInformation`) is supported on this OS.
pub fn hasStatBasic(): bool {
    const kb_name: [15]u16 = ['k', 'e', 'r', 'n', 'e', 'l', 'b', 'a', 's', 'e', '.', 'd', 'l', 'l', 0];
    const nt_name: [10]u16 = ['n', 't', 'd', 'l', 'l', '.', 'd', 'l', 'l', 0];
    const kb = unsafe { GetModuleHandleW(&kb_name) };
    if (kb == null) return false;
    if (unsafe { GetProcAddress(kb, "GetFileInformationByName") } == null) return false;
    const nt = unsafe { GetModuleHandleW(&nt_name) };
    if (nt == null) return false;
    return unsafe { GetProcAddress(nt, "NtQueryInformationByName") } != null;
}

/// Sets raw file information from `in_bytes` for `info_class`.
pub fn setFileInfoRaw(file: HANDLE, in_bytes: []const u8, info_class: FileInformationClass): NTSTATUS {
    let io = IO_STATUS_BLOCK{};
    return unsafe {
        NtSetInformationFile(file, &io, @ptrCast(@constCast(in_bytes.ptr)), @intCast(in_bytes.len), @intFromEnum(info_class))
    };
}

/// Sends an `NtFsControlFile` request and returns `(status, written_bytes)`.
pub fn fsControl(file: HANDLE, code: u32, input: []const u8, output: []u8): FsControlResult {
    let io = IO_STATUS_BLOCK{};
    const in_ptr: *!? = if (input.len == 0) null else unsafe { @ptrCast(@constCast(input.ptr)) };
    const out_ptr: *!? = if (output.len == 0) null else unsafe { @ptrCast(output.ptr) };
    const status = unsafe {
        NtFsControlFile(file, null, null, null, &io, code, in_ptr, @intCast(input.len), out_ptr, @intCast(output.len))
    };
    return FsControlResult{ status: status, written: io.Information };
}

pub fn getReparsePoint(file: HANDLE, buf: []u8): ([]const u8)? {
    const res = fsControl(file, FSCTL_GET_REPARSE_POINT, "", buf);
    if (!ntSuccess(res.status) || res.written > buf.len) return null;
    return buf[0..res.written];
}

pub fn setReparsePoint(file: HANDLE, data: []const u8): NTSTATUS {
    let empty: [0]u8 = undefined;
    return fsControl(file, FSCTL_SET_REPARSE_POINT, data, empty[0..0]).status;
}

/// Peeks the 16-byte fixed header of `FILE_PIPE_PEEK_BUFFER`.
pub fn peekPipe(pipe: HANDLE): ([4]u32)? {
    let raw: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const res = fsControl(pipe, FSCTL_PIPE_PEEK, "", raw[0..16]);
    if (!ntSuccess(res.status) && res.status != STATUS_BUFFER_OVERFLOW) return null;
    let out: [4]u32 = [0, 0, 0, 0];
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        const off = i * 4;
        out[i] = @as(u32, raw[off]) | (@as(u32, raw[off + 1]) << 8) | (@as(u32, raw[off + 2]) << 16) | (@as(u32, raw[off + 3]) << 24);
    }
    return out;
}
