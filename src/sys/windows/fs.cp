// Source: bun-v1.5.0 src/sys/windows/fs.rs | Eco: decouple

//! File system calls that report the same errors as Node.js. Paths are Win32 paths.
//! All heap scratch buffers and OS handles are deterministically released via `~init()`.

import nt from "./nt.cp";
import sync_io from "./sync_io.cp";
import console from "./console.cp";
import iovec from "../iovec.cp";
import open_flags from "../windows_format/open_flags.cp";
import reparse from "../windows_format/reparse.cp";
import path_syntax from "../windows_format/path_syntax.cp";
import file_time from "../windows_format/file_time.cp";
import wtf16 from "../windows_format/wtf16.cp";

pub type HANDLE = *!?;
pub type NTSTATUS = i32;
pub type BOOL = i32;
pub type DWORD = u32;
pub type Mode = u32;
pub type Win32Error = sync_io.Win32Error;
pub type OwnedHandle = sync_io.OwnedHandle;
pub type Interrupt = sync_io.Interrupt;
pub type IoVec = iovec.IoVec;
pub type IoVecMut = iovec.IoVecMut;

// ── Win32 / NT constants ────────────────────────────────────────────────────

pub const FILE_SHARE: u32 = 0x0000_0007; // READ | WRITE | DELETE
pub const FILE_TYPE_DISK: u32 = 0x0001;
pub const FILE_TYPE_CHAR: u32 = 0x0002;
pub const FILE_TYPE_PIPE: u32 = sync_io.FILE_TYPE_PIPE;

pub const FILE_OPEN: u32 = 1;
pub const FILE_CREATE: u32 = 2;
pub const FILE_OPEN_IF: u32 = 3;
pub const FILE_OVERWRITE_IF: u32 = 5;
pub const CREATE_NEW: u32 = 1;
pub const CREATE_ALWAYS: u32 = 2;
pub const OPEN_EXISTING: u32 = 3;
pub const OPEN_ALWAYS: u32 = 4;

pub const GENERIC_WRITE: u32 = 0x4000_0000;
pub const DELETE_ACCESS: u32 = 0x0001_0000;
pub const SYNCHRONIZE: u32 = 0x0010_0000;
pub const FILE_READ_DATA: u32 = 0x0000_0001;
pub const FILE_LIST_DIRECTORY: u32 = 0x0000_0001;
pub const FILE_WRITE_DATA: u32 = 0x0000_0002;
pub const FILE_APPEND_DATA: u32 = 0x0000_0004;
pub const FILE_READ_ATTRIBUTES: u32 = 0x0000_0080;
pub const FILE_WRITE_ATTRIBUTES: u32 = 0x0000_0100;

pub const FILE_DIRECTORY_FILE: u32 = 0x0000_0001;
pub const FILE_WRITE_THROUGH: u32 = 0x0000_0002;
pub const FILE_NO_INTERMEDIATE_BUFFERING: u32 = 0x0000_0008;
pub const FILE_SYNCHRONOUS_IO_NONALERT: u32 = nt.FILE_SYNCHRONOUS_IO_NONALERT;
pub const FILE_NON_DIRECTORY_FILE: u32 = 0x0000_0040;
pub const FILE_OPEN_FOR_BACKUP_INTENT: u32 = 0x0000_4000;
pub const FILE_OPEN_REPARSE_POINT: u32 = 0x0020_0000;
pub const FILE_OPEN_FOR_FREE_SPACE_QUERY: u32 = 0x0080_0000;

pub const FILE_FLAG_BACKUP_SEMANTICS: u32 = 0x0200_0000;
pub const FILE_ATTRIBUTE_READONLY: u32 = 0x0000_0001;
pub const FILE_ATTRIBUTE_DIRECTORY: u32 = 0x0000_0010;
pub const FILE_ATTRIBUTE_NORMAL: u32 = 0x0000_0080;
pub const FILE_ATTRIBUTE_REPARSE_POINT: u32 = 0x0000_0400;
pub const INVALID_FILE_ATTRIBUTES: u32 = 0xFFFF_FFFF;

pub const FILE_DEVICE_NAMED_PIPE: u32 = 0x0000_0011;
pub const FILE_DEVICE_NULL: u32 = 0x0000_0015;
pub const FILE_DEVICE_CONSOLE: u32 = 0x0000_0050;
pub const FILE_REMOTE_DEVICE: u32 = 0x0000_0010;

pub const MOVEFILE_REPLACE_EXISTING: u32 = 0x0000_0001;
pub const SYMBOLIC_LINK_FLAG_DIRECTORY: u32 = 0x0000_0001;
pub const SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE: u32 = 0x0000_0002;
pub const VOLUME_NAME_DOS: u32 = 0x0;
pub const VOLUME_NAME_NT: u32 = 0x2;
const DELETE_AT_CLOSE: u32 = 0x0000_0013; // DELETE | POSIX_SEMANTICS | IGNORE_READONLY_ATTRIBUTE

pub const S_IFIFO: Mode = 0o010000;
pub const S_IFCHR: Mode = 0o020000;
pub const S_IFDIR: Mode = 0o040000;
pub const S_IFREG: Mode = 0o100000;
pub const S_IFLNK: Mode = 0o120000;
pub const S_IRUSR: Mode = 0o000400;
pub const S_IWUSR: Mode = 0o000200;
pub const O_ACCMODE: i32 = 0o3;
const CRT_EMFILE: i32 = 24;

// Win32 error codes
pub const ERROR_INVALID_FUNCTION: u32 = 1;
pub const ERROR_FILE_NOT_FOUND: u32 = 2;
pub const ERROR_PATH_NOT_FOUND: u32 = 3;
pub const ERROR_TOO_MANY_OPEN_FILES: u32 = 4;
pub const ERROR_ACCESS_DENIED: u32 = 5;
pub const ERROR_INVALID_HANDLE: u32 = 6;
pub const ERROR_NOT_ENOUGH_MEMORY: u32 = 8;
pub const ERROR_INVALID_DATA: u32 = 13;
pub const ERROR_NOT_READY: u32 = 21;
pub const ERROR_SHARING_VIOLATION: u32 = 32;
pub const ERROR_HANDLE_EOF: u32 = 38;
pub const ERROR_NOT_SUPPORTED: u32 = 50;
pub const ERROR_BAD_NET_NAME: u32 = 67;
pub const ERROR_INVALID_PARAMETER: u32 = 87;
pub const ERROR_BROKEN_PIPE: u32 = 109;
pub const ERROR_INVALID_NAME: u32 = 123;
pub const ERROR_ALREADY_EXISTS: u32 = 183;
pub const ERROR_FILENAME_EXCED_RANGE: u32 = 206;
pub const ERROR_BAD_PIPE: u32 = 230;
pub const ERROR_NO_DATA: u32 = 232;
pub const ERROR_DIRECTORY: u32 = 267;
pub const ERROR_OPERATION_ABORTED: u32 = 995;
pub const ERROR_REQUEST_ABORTED: u32 = 1235;
pub const ERROR_NOT_A_REPARSE_POINT: u32 = 4390;
pub const ERROR_SYMLINK_NOT_SUPPORTED: u32 = 4392;
const WIN32_EISDIR: u32 = ERROR_INVALID_FUNCTION;

// NTSTATUS codes
pub const STATUS_SUCCESS: NTSTATUS = 0;
pub const STATUS_NOT_IMPLEMENTED: NTSTATUS = nt.STATUS_NOT_IMPLEMENTED;
pub const STATUS_NO_SUCH_FILE: NTSTATUS = nt.STATUS_NO_SUCH_FILE;
pub const STATUS_OBJECT_NAME_INVALID: NTSTATUS = @bitCast(@as(u32, 0xC000_0033));
pub const STATUS_OBJECT_NAME_NOT_FOUND: NTSTATUS = @bitCast(@as(u32, 0xC000_0034));
pub const STATUS_OBJECT_NAME_COLLISION: NTSTATUS = @bitCast(@as(u32, 0xC000_0035));
pub const STATUS_OBJECT_PATH_NOT_FOUND: NTSTATUS = @bitCast(@as(u32, 0xC000_003A));
pub const STATUS_SHARING_VIOLATION: NTSTATUS = @bitCast(@as(u32, 0xC000_0043));
pub const STATUS_DELETE_PENDING: NTSTATUS = @bitCast(@as(u32, 0xC000_0056));
pub const STATUS_CANNOT_DELETE: NTSTATUS = @bitCast(@as(u32, 0xC000_0121));
pub const STATUS_FILE_IS_A_DIRECTORY: NTSTATUS = @bitCast(@as(u32, 0xC000_00BA));
pub const STATUS_NOT_A_DIRECTORY: NTSTATUS = @bitCast(@as(u32, 0xC000_0103));
pub const STATUS_FILE_DELETED: NTSTATUS = @bitCast(@as(u32, 0xC000_0123));

const WIDE_PATH_CAP: usize = 32768;

// ── Win32 / NT C ABI structs & externs ──────────────────────────────────────

@c pub struct FILE_BASIC_INFORMATION { CreationTime: i64 = 0, LastAccessTime: i64 = 0, LastWriteTime: i64 = 0, ChangeTime: i64 = 0, FileAttributes: u32 = 0 }
@c pub struct FILE_STANDARD_INFORMATION { AllocationSize: i64 = 0, EndOfFile: i64 = 0, NumberOfLinks: u32 = 0, DeletePending: u8 = 0, Directory: u8 = 0 }
@c pub struct FILE_INTERNAL_INFORMATION { IndexNumber: i64 = 0 }
@c pub struct FILE_EA_INFORMATION { EaSize: u32 = 0 }
@c pub struct FILE_ACCESS_INFORMATION { AccessFlags: u32 = 0 }
@c pub struct FILE_POSITION_INFORMATION { CurrentByteOffset: i64 = 0 }
@c pub struct FILE_ALIGNMENT_INFORMATION { AlignmentRequirement: u32 = 0 }
@c pub struct FILE_NAME_INFORMATION { FileNameLength: u32 = 0, FileName: [1]u16 = [0] }
@c pub struct FILE_END_OF_FILE_INFORMATION { EndOfFile: i64 = 0 }
@c pub struct FILE_DISPOSITION_INFORMATION { DeleteFile: u8 = 0 }
@c pub struct FILE_DISPOSITION_INFORMATION_EX { Flags: u32 = 0 }
@c pub struct FILE_FS_DEVICE_INFORMATION { DeviceType: u32 = 0, Characteristics: u32 = 0 }
@c pub struct FILETIME { dwLowDateTime: u32 = 0, dwHighDateTime: u32 = 0 }
@c pub struct FILE_FS_VOLUME_INFORMATION { VolumeCreationTime: i64 = 0, VolumeSerialNumber: u32 = 0, VolumeLabelLength: u32 = 0, SupportsObjects: u8 = 0, VolumeLabel: [1]u16 = [0] }
@c pub struct FILE_FS_SIZE_INFORMATION { TotalAllocationUnits: i64 = 0, AvailableAllocationUnits: i64 = 0, SectorsPerAllocationUnit: u32 = 0, BytesPerSector: u32 = 0 }
@c pub struct FILE_FS_ATTRIBUTE_INFORMATION { FileSystemAttributes: u32 = 0, MaximumComponentNameLength: i32 = 0, FileSystemNameLength: u32 = 0, FileSystemName: [4]u16 = [0, 0, 0, 0] }

@c pub struct FILE_ALL_INFORMATION {
    BasicInformation: FILE_BASIC_INFORMATION = FILE_BASIC_INFORMATION{},
    StandardInformation: FILE_STANDARD_INFORMATION = FILE_STANDARD_INFORMATION{},
    InternalInformation: FILE_INTERNAL_INFORMATION = FILE_INTERNAL_INFORMATION{},
    EaInformation: FILE_EA_INFORMATION = FILE_EA_INFORMATION{},
    AccessInformation: FILE_ACCESS_INFORMATION = FILE_ACCESS_INFORMATION{},
    PositionInformation: FILE_POSITION_INFORMATION = FILE_POSITION_INFORMATION{},
    ModeInformation: nt.FILE_MODE_INFORMATION = nt.FILE_MODE_INFORMATION{},
    AlignmentInformation: FILE_ALIGNMENT_INFORMATION = FILE_ALIGNMENT_INFORMATION{},
    NameInformation: FILE_NAME_INFORMATION = FILE_NAME_INFORMATION{},
}

@c pub struct FILE_ID_FULL_DIR_INFORMATION {
    NextEntryOffset: u32 = 0, FileIndex: u32 = 0,
    CreationTime: i64 = 0, LastAccessTime: i64 = 0, LastWriteTime: i64 = 0, ChangeTime: i64 = 0,
    EndOfFile: i64 = 0, AllocationSize: i64 = 0,
    FileAttributes: u32 = 0, FileNameLength: u32 = 0, EaSize: u32 = 0,
    FileId: i64 = 0, FileName: [1]u16 = [0],
}

@c pub struct BY_HANDLE_FILE_INFORMATION {
    dwFileAttributes: u32 = 0,
    ftCreationTime: FILETIME = FILETIME{}, ftLastAccessTime: FILETIME = FILETIME{}, ftLastWriteTime: FILETIME = FILETIME{},
    dwVolumeSerialNumber: u32 = 0, nFileSizeHigh: u32 = 0, nFileSizeLow: u32 = 0,
    nNumberOfLinks: u32 = 0, nFileIndexHigh: u32 = 0, nFileIndexLow: u32 = 0,
}

pub const CopyProgressRoutine = *const fn (i64, i64, i64, i64, u32, u32, HANDLE, HANDLE, *!?) callconv(.c) u32;
pub const FillRandomFn = *const fn ([]u8) void;

@c {
    fn NtCreateFile(file_handle: *HANDLE!, desired_access: u32, object_attributes: *nt.OBJECT_ATTRIBUTES!, io_status_block: *nt.IO_STATUS_BLOCK!, allocation_size: (*i64!)?, file_attributes: u32, share_access: u32, create_disposition: u32, create_options: u32, ea_buffer: *!?, ea_length: u32): NTSTATUS;
    fn NtQueryInformationByName(object_attributes: *nt.OBJECT_ATTRIBUTES!, io_status_block: *nt.IO_STATUS_BLOCK!, file_information: *!?, length: u32, file_information_class: u32): NTSTATUS;
    fn NtCompareObjects(first: HANDLE, second: HANDLE): NTSTATUS;
    fn RtlNtStatusToDosError(status: NTSTATUS): u32;
    fn CreateFileW(file_name: [*]const u16!, desired_access: u32, share_mode: u32, security_attributes: *!?, creation_disposition: u32, flags_and_attributes: u32, template_file: HANDLE): HANDLE;
    fn GetFileType(file: HANDLE): DWORD;
    fn GetLastError(): DWORD;
    fn FlushFileBuffers(file: HANDLE): BOOL;
    fn CreateDirectoryW(path_name: [*]const u16!, security_attributes: *!?): BOOL;
    fn MoveFileExW(existing_name: [*]const u16!, new_name: [*]const u16!, flags: u32): BOOL;
    fn CreateHardLinkW(file_name: [*]const u16!, existing_name: [*]const u16!, security: *!?): BOOL;
    fn CreateSymbolicLinkW(symlink_name: [*]const u16!, target_name: [*]const u16!, flags: u32): u8;
    fn GetFinalPathNameByHandleW(file: HANDLE, buf: [*]u16!, cch_buf: u32, flags: u32): u32;
    fn GetFileAttributesW(file_name: [*]const u16!): u32;
    fn SetFileAttributesW(file_name: [*]const u16!, attributes: u32): BOOL;
    fn GetFileInformationByHandle(file: HANDLE, info: *BY_HANDLE_FILE_INFORMATION!): BOOL;
    fn CopyFileExW(existing_name: [*]const u16!, new_name: [*]const u16!, progress_routine: CopyProgressRoutine, data: *!?, cancel: (*BOOL!)?, copy_flags: u32): BOOL;
    fn _open_osfhandle(osfhandle: isize, flags: i32): i32;
    fn _get_osfhandle(fd: i32): isize;
    fn _errno(): *i32!;
}

// ── RAII scratch buffers ────────────────────────────────────────────────────

struct WideScratch {
    ptr: ([*]u16)? = null,
    cap: usize = 0,
    static fn alloc(cap: usize): WideScratch {
        const mem = unsafe { std.heap.c_allocator.alloc(u16, cap) catch @panic("OOM") };
        return WideScratch{ ptr: mem.ptr, cap: cap };
    }
    fn sliceMut(*_): []u16 { if (p := _.ptr) return unsafe { p[0.._.cap] }; return []; }
    ~init() { if (p := _.ptr) { if (_.cap > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.cap = 0; }
}

struct ByteScratch {
    ptr: ([*]u8)? = null,
    cap: usize = 0,
    static fn alloc(cap: usize): ByteScratch {
        const mem = unsafe { std.heap.c_allocator.alloc(u8, cap) catch @panic("OOM") };
        return ByteScratch{ ptr: mem.ptr, cap: cap };
    }
    fn sliceMut(*_): []u8 { if (p := _.ptr) return unsafe { p[0.._.cap] }; return []; }
    ~init() { if (p := _.ptr) { if (_.cap > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.cap = 0; }
}

// ── Descriptor / Error / Result abstractions ────────────────────────────────

pub enum FdKind: u8 { Invalid, Crt, System }
pub enum StdioTag: u8 { Stdin, Stdout, Stderr }

pub struct Fd {
    raw_handle: HANDLE = null,
    crt_fd: i32 = -1,
    kind_val: FdKind = .Invalid,
    stdio: StdioTag? = null,

    static fn invalid(): Fd {
        return Fd{ raw_handle: sync_io.invalidHandleValue(), crt_fd: -1, kind_val: .Invalid };
    }

    static fn fromCrt(crt: i32): Fd {
        if (crt < 0) return Fd.invalid();
        const raw = unsafe { _get_osfhandle(crt) };
        const handle: HANDLE = unsafe { @ptrFromInt(@as(usize, @bitCast(raw))) };
        return Fd{ raw_handle: handle, crt_fd: crt, kind_val: .Crt };
    }

    static fn fromSystem(handle: HANDLE): Fd {
        if (!sync_io.isValidHandle(handle)) return Fd.invalid();
        return Fd{ raw_handle: handle, crt_fd: -1, kind_val: .System };
    }

    fn native(): HANDLE { return _.raw_handle; }
    fn kind(): FdKind { return _.kind_val; }
    fn stdioTag(): StdioTag? { return _.stdio; }
}

pub enum Tag: u8 {
    open, read, write, ftruncate, fsync, fdatasync,
    stat, lstat, fstat, statfs,
    mkdir, mkdtemp, unlink, rmdir, rename, link, symlink, readlink, realpath,
    chmod, fchmod, utime, lutime, futime,
}

pub struct TimeLike { sec: i64 = 0, nsec: i64 = 0 }

pub struct SysError {
    errno_code: i32 = 0,
    win32_code: u32 = 0,
    tag: Tag = .open,
    fd: Fd = Fd{},
    path: wtf16.OwnedBytes = wtf16.OwnedBytes{},
    dest: wtf16.OwnedBytes = wtf16.OwnedBytes{},

    fn isOk(): bool { return _.win32_code == 0 && _.errno_code == 0; }

    static fn fromWin32(code: u32, tag: Tag): SysError {
        return SysError{ errno_code: win32ToNodeErrno(code), win32_code: code, tag: tag };
    }

    fn withPath(move _, p: []const u8): SysError {
        let out = move _;
        out.path = copyOwnedBytes(p);
        return move out;
    }

    fn withDest(move _, d: []const u8): SysError {
        let out = move _;
        out.dest = copyOwnedBytes(d);
        return move out;
    }

    fn withFd(move _, fd: Fd): SysError {
        let out = move _;
        out.fd = fd;
        return move out;
    }

    ~init() {
        _.path.~init();
        _.dest.~init();
    }
}

fn copyOwnedBytes(src: []const u8): wtf16.OwnedBytes {
    if (src.len == 0) return wtf16.OwnedBytes{};
    const mem = unsafe { std.heap.c_allocator.alloc(u8, src.len) catch @panic("OOM") };
    unsafe { @memcpy(mem, src); }
    return wtf16.OwnedBytes{ ptr: mem.ptr, len_val: src.len, cap_val: src.len };
}

pub fn win32ToNodeErrno(code: u32): i32 {
    return switch (code) {
        0 => 0,
        ERROR_INVALID_FUNCTION => 21, // EISDIR
        ERROR_FILE_NOT_FOUND, ERROR_PATH_NOT_FOUND, ERROR_BAD_NET_NAME => 2, // ENOENT
        ERROR_TOO_MANY_OPEN_FILES => 24, // EMFILE
        ERROR_ACCESS_DENIED => 13, // EACCES
        ERROR_INVALID_HANDLE => 9, // EBADF
        ERROR_NOT_ENOUGH_MEMORY => 12, // ENOMEM
        ERROR_INVALID_DATA, ERROR_INVALID_PARAMETER, ERROR_INVALID_NAME => 22, // EINVAL
        ERROR_NOT_READY => 19, // ENODEV
        ERROR_SHARING_VIOLATION => 16, // EBUSY
        ERROR_NOT_SUPPORTED, ERROR_SYMLINK_NOT_SUPPORTED => 38, // ENOSYS
        ERROR_BROKEN_PIPE, ERROR_BAD_PIPE, ERROR_NO_DATA => 32, // EPIPE
        ERROR_ALREADY_EXISTS => 17, // EEXIST
        ERROR_FILENAME_EXCED_RANGE => 36, // ENAMETOOLONG
        ERROR_DIRECTORY => 20, // ENOTDIR
        ERROR_OPERATION_ABORTED, ERROR_REQUEST_ABORTED => 125, // ECANCELED
        else => 5, // EIO
    };
}

pub struct VoidResult { err: SysError = SysError{}, fn isOk(): bool { return _.err.isOk(); } ~init() { _.err.~init(); } }
pub struct SizeResult { value: usize = 0, err: SysError = SysError{}, fn isOk(): bool { return _.err.isOk(); } ~init() { _.err.~init(); } }
pub struct FdResult { fd: Fd = Fd{}, err: SysError = SysError{}, fn isOk(): bool { return _.err.isOk(); } ~init() { _.err.~init(); } }
pub struct OptFdResult { fd: Fd? = null, err: SysError = SysError{}, fn isOk(): bool { return _.err.isOk(); } ~init() { _.err.~init(); } }
pub struct BytesResult { bytes: wtf16.OwnedBytes = wtf16.OwnedBytes{}, err: SysError = SysError{}, fn isOk(): bool { return _.err.isOk(); } ~init() { _.bytes.~init(); _.err.~init(); } }
pub struct StatResult { stat: Stat = Stat{}, err: SysError = SysError{}, fn isOk(): bool { return _.err.isOk(); } ~init() { _.err.~init(); } }
pub struct StatFSResult { statfs: StatFS = StatFS{}, err: SysError = SysError{}, fn isOk(): bool { return _.err.isOk(); } ~init() { _.err.~init(); } }

struct NtHandleOutcome { handle: OwnedHandle = OwnedHandle{}, status: NTSTATUS = STATUS_SUCCESS, fn isOk(): bool { return nt.ntSuccess(_.status); } ~init() { _.handle.~init(); } }
struct WinHandleOutcome { handle: OwnedHandle = OwnedHandle{}, err_code: u32 = 0, fn isOk(): bool { return _.err_code == 0; } ~init() { _.handle.~init(); } }
struct DeleteOpenOutcome { handle: OwnedHandle = OwnedHandle{}, attributes: u32 = 0, err_code: u32 = 0, fn isOk(): bool { return _.err_code == 0; } ~init() { _.handle.~init(); } }
struct WideEncodeOutcome { len: usize = 0, err_code: u32 = 0 }
struct VolSerialOutcome { serial: i64 = 0, err_code: u32 = 0 }
struct StatBasicOutcome { info: nt.FILE_STAT_BASIC_INFORMATION = nt.FILE_STAT_BASIC_INFORMATION{}, err_code: u32 = 0 }
struct LinkLenOutcome { len: usize = 0, err_code: u32 = 0 }
struct StatWinOutcome { stat: Stat = Stat{}, err_code: u32 = 0 }

// ── Error & handle helpers ──────────────────────────────────────────────────

fn encodeErrorToWin32(e: wtf16.EncodeError): u32 {
    return switch (e) {
        .Malformed => ERROR_INVALID_NAME,
        .TooLong => ERROR_FILENAME_EXCED_RANGE,
    };
}

fn ntStatusToWin32(status: NTSTATUS): u32 {
    if (nt.ntSuccess(status)) return 0;
    return unsafe { RtlNtStatusToDosError(status) };
}

fn lastWin32Error(): u32 {
    const code = unsafe { GetLastError() };
    return if (code == 0) ERROR_INVALID_FUNCTION else code;
}

fn checkWin32Bool(rc: BOOL): u32 {
    return if (rc != 0) 0 else lastWin32Error();
}

fn checkHandle(fd: Fd): HANDLE? {
    const h = fd.native();
    if (!sync_io.isValidHandle(h)) return null;
    return h;
}

pub fn isDiskFile(fd: Fd): bool {
    if (h := checkHandle(fd)) return unsafe { GetFileType(h) } == FILE_TYPE_DISK;
    return false;
}

/// Whether one is a duplicate of the other. Does not wait for requests in progress.
pub fn isSameObject(a: Fd, b: Fd): bool {
    const ha = checkHandle(a) ?? return false;
    const hb = checkHandle(b) ?? return false;
    return unsafe { NtCompareObjects(ha, hb) } == STATUS_SUCCESS;
}

fn encodeWidePathChecked(path: []const u8, scratch: *WideScratch): WideEncodeOutcome {
    let buf = scratch.sliceMut();
    if (buf.len == 0) return WideEncodeOutcome{ err_code: ERROR_FILENAME_EXCED_RANGE };
    const res = wtf16.encode(path, buf[0 .. buf.len - 1]);
    if (e := res.err) return WideEncodeOutcome{ err_code: encodeErrorToWin32(e) };
    buf[res.len] = 0;
    return WideEncodeOutcome{ len: res.len };
}

fn resolveNtPath(path: []const u8): nt.NtPath {
    let scratch = WideScratch.alloc(WIDE_PATH_CAP);
    const enc = encodeWidePathChecked(path, &scratch);
    if (enc.err_code != 0) return nt.NtPath{ err_code: enc.err_code };
    return nt.NtPath.init(scratch.sliceMut(), enc.len);
}

fn resolveNtPathToOpen(path: []const u8): nt.NtPath {
    let nt_path = resolveNtPath(path);
    if (!nt_path.isOk()) return nt.NtPath{ err_code: nt_path.err_code };
    if (path_syntax.toConsolePath(nt_path.fullName()) != null
        && !path_syntax.isDevicePathOrStem(path))
    {
        return nt.NtPath{ err_code: ERROR_FILE_NOT_FOUND };
    }
    return move nt_path;
}

/// Resolves `path` against the current directory into `\\?\` form. Fails like `open`.
pub fn verbatimPath(path: []const u8): BytesResult {
    const nt_path = resolveNtPathToOpen(path);
    if (!nt_path.isOk()) return BytesResult{ err: SysError.fromWin32(nt_path.err_code, .open).withPath(path) };
    const full = nt_path.fullName();
    const nt_prefix: [4]u16 = ['\\', '?', '?', '\\'];
    if (full.len < 4 || !std.mem.eql(u16, full[0..4], nt_prefix[0..4])) {
        return BytesResult{ err: SysError.fromWin32(ERROR_PATH_NOT_FOUND, .open).withPath(path) };
    }
    const rest = full[4..];
    let wide = WideScratch.alloc(4 + rest.len + 1);
    let wbuf = wide.sliceMut();
    wbuf[0] = '\\';
    wbuf[1] = '\\';
    wbuf[2] = '?';
    wbuf[3] = '\\';
    @memcpy(wbuf[4 .. 4 + rest.len], rest);
    wbuf[4 + rest.len] = 0;
    const decoded = wtf16.decodeUntilNul(wbuf[0 .. 4 + rest.len]);
    return BytesResult{ bytes: move decoded };
}

/// Whether `path` names a pipe, a console or another device.
pub fn isDevicePath(path: []const u8): bool {
    const nt_path = resolveNtPath(path);
    if (!nt_path.isOk()) return false;
    return path_syntax.isDeviceName(nt_path.fullName());
}

// ── NtCreateFile / Open helpers ─────────────────────────────────────────────

pub struct NtCreateFileOptions {
    access_mask: u32 = 0,
    disposition: u32 = FILE_OPEN,
    options: u32 = 0,
    attributes: u32 = 0,
    sharing_mode: u32 = FILE_SHARE,
}

fn ntCreateFile(root: HANDLE, name: []const u16, opts: NtCreateFileOptions): NtHandleOutcome {
    let uname = nt.toUnicodeString(name) ?? return NtHandleOutcome{ status: nt.STATUS_NAME_TOO_LONG };
    let attrs = nt.OBJECT_ATTRIBUTES{
        Length: @sizeOf(nt.OBJECT_ATTRIBUTES),
        RootDirectory: root,
        ObjectName: unsafe { &uname },
        Attributes: nt.OBJ_CASE_INSENSITIVE,
        SecurityDescriptor: null,
        SecurityQualityOfService: null,
    };
    let iosb = nt.IO_STATUS_BLOCK{};
    let raw_handle: HANDLE = null;
    const status = unsafe {
        NtCreateFile(
            &raw_handle, opts.access_mask, &attrs, &iosb, null,
            opts.attributes, opts.sharing_mode, opts.disposition, opts.options, null, 0,
        )
    };
    if (!nt.ntSuccess(status)) return NtHandleOutcome{ status: status };
    return NtHandleOutcome{ handle: OwnedHandle.fromRaw(raw_handle), status: STATUS_SUCCESS };
}

fn openExisting(root: HANDLE, name: []const u16, access_mask: u32, options: u32): NtHandleOutcome {
    return ntCreateFile(root, name, NtCreateFileOptions{
        access_mask: access_mask,
        disposition: FILE_OPEN,
        options: options | FILE_OPEN_FOR_BACKUP_INTENT,
        attributes: 0,
        sharing_mode: FILE_SHARE,
    });
}

/// Adds the access rights and options that `CreateFileW` adds.
fn openSynchronous(root: HANDLE, name: []const u16, access: u32, options: u32): WinHandleOutcome {
    const full_access = access | SYNCHRONIZE | FILE_READ_ATTRIBUTES;
    const full_options = options | FILE_SYNCHRONOUS_IO_NONALERT;
    let res = openExisting(root, name, full_access, full_options);
    if (!res.isOk()) return WinHandleOutcome{ err_code: ntStatusToWin32(res.status) };
    return WinHandleOutcome{ handle: move res.handle };
}

enum FollowSymlinks: u8 {
    Yes,
    No,
    fn createOptions(): u32 {
        return switch (_) { .Yes => 0, .No => FILE_OPEN_REPARSE_POINT };
    }
}

// ── open ────────────────────────────────────────────────────────────────────

let g_umask: std.atomic.Value(u32) = std.atomic.Value(u32).init(0);

pub fn umask(mode: Mode): Mode {
    return g_umask.swap(mode & (S_IRUSR | S_IWUSR), .monotonic);
}

pub fn currentUmask(): Mode {
    return g_umask.load(.monotonic);
}

fn createFile(nt_path: *const nt.NtPath, params: open_flags.CreateParams): WinHandleOutcome {
    if (console_path := path_syntax.toConsolePath(nt_path.fullName())) {
        let disposition: u32 = OPEN_EXISTING;
        if (params.disposition == FILE_CREATE) disposition = CREATE_NEW
        else if (params.disposition == FILE_OPEN_IF) disposition = OPEN_ALWAYS
        else if (params.disposition == FILE_OVERWRITE_IF) disposition = CREATE_ALWAYS;
        const flags = FILE_FLAG_BACKUP_SEMANTICS | params.attributes;
        let nul_buf = WideScratch.alloc(console_path.len + 1);
        let dst = nul_buf.sliceMut();
        @memcpy(dst[0..console_path.len], console_path);
        dst[console_path.len] = 0;
        const raw = unsafe { CreateFileW(dst.ptr, params.access, FILE_SHARE, null, disposition, flags, null) };
        if (!sync_io.isValidHandle(raw)) return WinHandleOutcome{ err_code: lastWin32Error() };
        return WinHandleOutcome{ handle: OwnedHandle.fromRaw(raw) };
    }
    const rn = nt_path.rootAndName();
    let res = ntCreateFile(rn.root, rn.name, NtCreateFileOptions{
        access_mask: params.access,
        disposition: params.disposition,
        options: params.options,
        attributes: params.attributes,
        sharing_mode: FILE_SHARE,
    });
    if (!res.isOk()) {
        if (res.status == STATUS_OBJECT_NAME_COLLISION && params.disposition != FILE_CREATE) {
            return WinHandleOutcome{ err_code: WIN32_EISDIR };
        }
        if (res.status == STATUS_FILE_IS_A_DIRECTORY && params.should_truncate) {
            return WinHandleOutcome{ err_code: WIN32_EISDIR };
        }
        return WinHandleOutcome{ err_code: ntStatusToWin32(res.status) };
    }
    return WinHandleOutcome{ handle: move res.handle };
}

/// Transfers ownership of `handle` to a new CRT descriptor. Returns -1 and sets `errno` on failure.
pub fn openOsfhandle(handle: HANDLE): i32 {
    const raw: isize = unsafe { @bitCast(@intFromPtr(handle)) };
    return unsafe { _open_osfhandle(raw, 0) };
}

fn intoCrtFd(move file: OwnedHandle): FdResult {
    const crt_fd = openOsfhandle(file.asRaw());
    if (crt_fd == -1) {
        const last_err = unsafe { _errno().* };
        const code: u32 = if (last_err == CRT_EMFILE) ERROR_TOO_MANY_OPEN_FILES else lastWin32Error();
        return FdResult{ err: SysError.fromWin32(code, .open) };
    }
    let owned = move file;
    * = owned.intoRaw();
    return FdResult{ fd: Fd.fromCrt(crt_fd) };
}

/// Returns a CRT descriptor.
pub fn open(path: []const u8, flags: i32, mode: Mode): FdResult {
    const nt_path = resolveNtPathToOpen(path);
    if (!nt_path.isOk()) return FdResult{ err: SysError.fromWin32(nt_path.err_code, .open).withPath(path) };
    const params = open_flags.translate(flags, mode & ~currentUmask()) ?? {
        return FdResult{ err: SysError.fromWin32(ERROR_INVALID_PARAMETER, .open).withPath(path) };
    };
    let opened = createFile(&nt_path, params);
    if (!opened.isOk()) return FdResult{ err: SysError.fromWin32(opened.err_code, .open).withPath(path) };
    if (params.should_truncate && unsafe { GetFileType(opened.handle.asRaw()) } == FILE_TYPE_DISK) {
        const trunc_err = setSize(opened.handle.asRaw(), 0);
        if (trunc_err != 0) return FdResult{ err: SysError.fromWin32(trunc_err, .open).withPath(path) };
    }
    let res = intoCrtFd(move opened.handle);
    if (!res.isOk()) return FdResult{ err: (move res.err).withPath(path) };
    return move res;
}

// ── read / write ────────────────────────────────────────────────────────────

union(enum) IoPosition { current: void, offset: i64, offset_no_restore: i64 }

fn queryFileInfoRawStruct(comptime T: type, file: HANDLE, info_class: nt.FileInformationClass, out: *T): NTSTATUS {
    const ptr: [*]u8! = unsafe { @ptrCast(out) };
    return nt.queryFileInfoRaw(file, unsafe { ptr[0..@sizeOf(T)] }, info_class);
}

fn setFileInfoRawStruct(comptime T: type, file: HANDLE, info_class: nt.FileInformationClass, val: *const T): NTSTATUS {
    const ptr: [*]const u8! = unsafe { @ptrCast(val) };
    return nt.setFileInfoRaw(file, unsafe { ptr[0..@sizeOf(T)] }, info_class);
}

fn queryVolumeInfoRawStruct(comptime T: type, file: HANDLE, info_class: nt.FsInformationClass, out: *T): NTSTATUS {
    const ptr: [*]u8! = unsafe { @ptrCast(out) };
    return nt.queryVolumeInfoRaw(file, unsafe { ptr[0..@sizeOf(T)] }, info_class);
}

fn queryPosIfDisk(handle: HANDLE, out_pos: *FILE_POSITION_INFORMATION): bool {
    if (unsafe { GetFileType(handle) } != FILE_TYPE_DISK) return false;
    return nt.ntSuccess(queryFileInfoRawStruct(FILE_POSITION_INFORMATION, handle, .FilePositionInformation, out_pos));
}

fn runReadAtPosition(fd: Fd, vecs: []const IoVecMut, position: IoPosition, interrupt: (*Interrupt!)?): sync_io.IoResult {
    const handle = checkHandle(fd) ?? return sync_io.IoResult{ err: Win32Error{ code: ERROR_INVALID_HANDLE } };
    const ctx = sync_io.Context.mayBeOverlapped(interrupt);
    let io_res = sync_io.IoResult{};
    switch (position) {
        .current => { io_res = sync_io.readv(handle, vecs, null, ctx); },
        .offset off => {
            if (off < 0) return sync_io.IoResult{ err: Win32Error{ code: ERROR_INVALID_PARAMETER } };
            let saved_pos = FILE_POSITION_INFORMATION{};
            const restore = queryPosIfDisk(handle, &saved_pos);
            io_res = sync_io.readv(handle, vecs, off, ctx);
            if (restore) * = setFileInfoRawStruct(FILE_POSITION_INFORMATION, handle, .FilePositionInformation, &saved_pos);
        },
        .offset_no_restore off => {
            if (off < 0) return sync_io.IoResult{ err: Win32Error{ code: ERROR_INVALID_PARAMETER } };
            io_res = sync_io.readv(handle, vecs, off, ctx);
        },
    }
    if (io_res.err.code == ERROR_ACCESS_DENIED) io_res.err.code = ERROR_INVALID_HANDLE;
    return io_res;
}

fn runWriteAtPosition(fd: Fd, vecs: []const IoVec, position: IoPosition, interrupt: (*Interrupt!)?): sync_io.IoResult {
    const handle = checkHandle(fd) ?? return sync_io.IoResult{ err: Win32Error{ code: ERROR_INVALID_HANDLE } };
    const ctx = sync_io.Context.mayBeOverlapped(interrupt);
    let io_res = sync_io.IoResult{};
    switch (position) {
        .current => { io_res = sync_io.writev(handle, vecs, null, ctx); },
        .offset off => {
            if (off < 0) return sync_io.IoResult{ err: Win32Error{ code: ERROR_INVALID_PARAMETER } };
            let saved_pos = FILE_POSITION_INFORMATION{};
            const restore = queryPosIfDisk(handle, &saved_pos);
            io_res = sync_io.writev(handle, vecs, off, ctx);
            if (restore) * = setFileInfoRawStruct(FILE_POSITION_INFORMATION, handle, .FilePositionInformation, &saved_pos);
        },
        .offset_no_restore off => {
            if (off < 0) return sync_io.IoResult{ err: Win32Error{ code: ERROR_INVALID_PARAMETER } };
            io_res = sync_io.writev(handle, vecs, off, ctx);
        },
    }
    if (io_res.err.code == ERROR_ACCESS_DENIED) io_res.err.code = ERROR_INVALID_HANDLE;
    return io_res;
}

fn readWith(fd: Fd, vecs: []const IoVecMut, position: IoPosition, interrupt: (*Interrupt!)?): SizeResult {
    while (true) {
        const res = runReadAtPosition(fd, vecs, position, interrupt);
        if (res.isOk()) return SizeResult{ value: res.bytes };
        if (res.err.code == ERROR_HANDLE_EOF || res.err.code == ERROR_BROKEN_PIPE) return SizeResult{ value: 0 };
        if (res.err.code == ERROR_OPERATION_ABORTED && fd.kind() == .System && interrupt == null) {
            const hkind = guessHandle(fd);
            if (hkind == .Pipe || hkind == .Tty) continue;
        }
        return SizeResult{ err: SysError.fromWin32(res.err.code, .read).withFd(fd) };
    }
}

fn writeWith(fd: Fd, vecs: []const IoVec, position: IoPosition, interrupt: (*Interrupt!)?): SizeResult {
    let res = runWriteAtPosition(fd, vecs, position, interrupt);
    if (res.isOk()) return SizeResult{ value: res.bytes };
    if (res.err.code == ERROR_BROKEN_PIPE || res.err.code == ERROR_NO_DATA) res.err.code = ERROR_BAD_PIPE;
    return SizeResult{ err: SysError.fromWin32(res.err.code, .write).withFd(fd) };
}

/// Reads and writes inside `Interrupt.run`.
pub struct InterruptibleIo {
    interrupt: *Interrupt!,

    fn readv(fd: Fd, vecs: []const IoVecMut, offset: i64?): SizeResult {
        const pos: IoPosition = if (off := offset) IoPosition{ offset: off } else IoPosition{ current: {} };
        return readWith(fd, vecs, pos, _.interrupt);
    }

    fn readBuf(fd: Fd, buf: []u8, offset: i64?): SizeResult {
        const vecs: [1]IoVecMut = [IoVecMut.init(buf)];
        return _.readv(fd, vecs[0..1], offset);
    }

    fn write(fd: Fd, buf: []const u8): SizeResult {
        const vecs: [1]IoVec = [IoVec.init(buf)];
        return writeWith(fd, vecs[0..1], IoPosition{ current: {} }, _.interrupt);
    }
}

pub fn readv(fd: Fd, vecs: []const IoVecMut): SizeResult { return readWith(fd, vecs, IoPosition{ current: {} }, null); }
pub fn preadv(fd: Fd, vecs: []const IoVecMut, offset: i64): SizeResult { return readWith(fd, vecs, IoPosition{ offset: offset }, null); }
pub fn read(fd: Fd, buf: []u8): SizeResult { const v: [1]IoVecMut = [IoVecMut.init(buf)]; return readv(fd, v[0..1]); }
pub fn pread(fd: Fd, buf: []u8, offset: i64): SizeResult { const v: [1]IoVecMut = [IoVecMut.init(buf)]; return preadv(fd, v[0..1], offset); }
pub fn writev(fd: Fd, vecs: []const IoVec): SizeResult { return writeWith(fd, vecs, IoPosition{ current: {} }, null); }
pub fn pwritev(fd: Fd, vecs: []const IoVec, offset: i64): SizeResult { return writeWith(fd, vecs, IoPosition{ offset: offset }, null); }
pub fn write(fd: Fd, buf: []const u8): SizeResult { const v: [1]IoVec = [IoVec.init(buf)]; return writev(fd, v[0..1]); }
pub fn pwrite(fd: Fd, buf: []const u8, offset: i64): SizeResult { const v: [1]IoVec = [IoVec.init(buf)]; return pwritev(fd, v[0..1], offset); }

fn selectPosition(fd: Fd, offset: i64): IoPosition {
    if (fd.kind() == .Crt || fd.stdioTag() != null) return IoPosition{ offset: offset };
    return IoPosition{ offset_no_restore: offset };
}

/// `pread` that leaves the file position of a plain `HANDLE` moved.
pub fn preadNoRestore(fd: Fd, buf: []u8, offset: i64): SizeResult {
    const v: [1]IoVecMut = [IoVecMut.init(buf)];
    return readWith(fd, v[0..1], selectPosition(fd, offset), null);
}

/// See `preadNoRestore`.
pub fn pwriteNoRestore(fd: Fd, buf: []const u8, offset: i64): SizeResult {
    const v: [1]IoVec = [IoVec.init(buf)];
    return writeWith(fd, v[0..1], selectPosition(fd, offset), null);
}

fn setSize(file: HANDLE, size: i64): u32 {
    const info = FILE_END_OF_FILE_INFORMATION{ EndOfFile: size };
    return ntStatusToWin32(setFileInfoRawStruct(FILE_END_OF_FILE_INFORMATION, file, .FileEndOfFileInformation, &info));
}

pub fn ftruncate(fd: Fd, size: i64): VoidResult {
    const handle = checkHandle(fd) ?? return VoidResult{ err: SysError.fromWin32(ERROR_INVALID_HANDLE, .ftruncate).withFd(fd) };
    const code = setSize(handle, size);
    if (code != 0) return VoidResult{ err: SysError.fromWin32(code, .ftruncate).withFd(fd) };
    return VoidResult{};
}

pub fn fsync(fd: Fd): VoidResult {
    const handle = checkHandle(fd) ?? return VoidResult{ err: SysError.fromWin32(ERROR_INVALID_HANDLE, .fsync).withFd(fd) };
    const code = checkWin32Bool(unsafe { FlushFileBuffers(handle) });
    if (code != 0) return VoidResult{ err: SysError.fromWin32(code, .fsync).withFd(fd) };
    return VoidResult{};
}

pub fn fdatasync(fd: Fd): VoidResult {
    const handle = checkHandle(fd) ?? return VoidResult{ err: SysError.fromWin32(ERROR_INVALID_HANDLE, .fdatasync).withFd(fd) };
    const code = checkWin32Bool(unsafe { FlushFileBuffers(handle) });
    if (code != 0) return VoidResult{ err: SysError.fromWin32(code, .fdatasync).withFd(fd) };
    return VoidResult{};
}

// ── stat ────────────────────────────────────────────────────────────────────

pub struct Stat {
    st_dev: u64 = 0, st_mode: u64 = 0, st_nlink: u64 = 0, st_uid: u64 = 0, st_gid: u64 = 0,
    st_rdev: u64 = 0, st_ino: u64 = 0, st_size: u64 = 0, st_blksize: u64 = 0, st_blocks: u64 = 0,
    st_atime: i64 = 0, st_atime_nsec: i64 = 0, st_mtime: i64 = 0, st_mtime_nsec: i64 = 0,
    st_ctime: i64 = 0, st_ctime_nsec: i64 = 0, st_birthtime: i64 = 0, st_birthtime_nsec: i64 = 0,

    fn isSameFile(other: Stat): bool {
        if (_.st_ino == 0 || _.st_ino == 0xFFFF_FFFF_FFFF_FFFF) return false;
        return _.st_dev == other.st_dev && _.st_ino == other.st_ino;
    }

    static fn newDevice(mode: Mode, device_type: u32): Stat {
        return Stat{ st_mode: @as(u64, mode), st_nlink: 1, st_rdev: @as(u64, device_type) << 16 };
    }

    static fn fromBasicInfo(info: nt.FILE_STAT_BASIC_INFORMATION, link_size: usize?): Stat {
        if (info.DeviceType == FILE_DEVICE_NULL) {
            let dev = Stat.newDevice(S_IFCHR | 0o666, FILE_DEVICE_NULL);
            dev.st_blksize = 4096;
            return dev;
        }
        let kind: Mode = S_IFREG;
        let size: u64 = @bitCast(info.EndOfFile);
        if (ls := link_size) { kind = S_IFLNK; size = @as(u64, ls); }
        else if ((info.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) { kind = S_IFDIR; size = 0; }
        const permissions: Mode = if ((info.FileAttributes & FILE_ATTRIBUTE_READONLY) == 0) 0o666 else 0o444;
        const atime = file_time.toTimespec(info.LastAccessTime);
        const mtime = file_time.toTimespec(info.LastWriteTime);
        const ctime = file_time.toTimespec(info.ChangeTime);
        const birthtime = file_time.toTimespec(info.CreationTime);
        const dev_u32: u32 = @truncate(@as(u64, @bitCast(info.VolumeSerialNumber)));
        const alloc_u64: u64 = @bitCast(info.AllocationSize);
        return Stat{
            st_dev: @as(u64, dev_u32), st_mode: @as(u64, kind | permissions), st_nlink: @as(u64, info.NumberOfLinks),
            st_ino: @bitCast(info.FileId), st_size: size, st_blksize: 4096, st_blocks: alloc_u64 >> 9,
            st_atime: atime.sec, st_atime_nsec: atime.nsec, st_mtime: mtime.sec, st_mtime_nsec: mtime.nsec,
            st_ctime: ctime.sec, st_ctime_nsec: ctime.nsec, st_birthtime: birthtime.sec, st_birthtime_nsec: birthtime.nsec,
        };
    }
}

fn queryVolumeSerialNumber(file: HANDLE): VolSerialOutcome {
    let vol = FILE_FS_VOLUME_INFORMATION{};
    const status = queryVolumeInfoRawStruct(FILE_FS_VOLUME_INFORMATION, file, .FileFsVolumeInformation, &vol);
    if (status == STATUS_NOT_IMPLEMENTED) return VolSerialOutcome{ serial: 0 };
    if (!nt.ntSuccess(status)) return VolSerialOutcome{ err_code: ntStatusToWin32(status) };
    return VolSerialOutcome{ serial: @as(i64, vol.VolumeSerialNumber) };
}

fn queryStatBasic(file: HANDLE): StatBasicOutcome {
    if (nt.hasStatBasic()) {
        let info = nt.FILE_STAT_BASIC_INFORMATION{};
        const st = queryFileInfoRawStruct(nt.FILE_STAT_BASIC_INFORMATION, file, .FileStatBasicInformation, &info);
        if (nt.ntSuccess(st) && ((info.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0 || reparse.isLinkTag(info.ReparseTag))) {
            return StatBasicOutcome{ info: info };
        }
    }
    let device = FILE_FS_DEVICE_INFORMATION{};
    const dev_st = queryVolumeInfoRawStruct(FILE_FS_DEVICE_INFORMATION, file, .FileFsDeviceInformation, &device);
    if (!nt.ntSuccess(dev_st)) return StatBasicOutcome{ err_code: ntStatusToWin32(dev_st) };
    if (device.DeviceType == FILE_DEVICE_NULL) {
        return StatBasicOutcome{ info: nt.FILE_STAT_BASIC_INFORMATION{ DeviceType: device.DeviceType } };
    }
    let all = FILE_ALL_INFORMATION{};
    const all_st = queryFileInfoRawStruct(FILE_ALL_INFORMATION, file, .FileAllInformation, &all);
    if (!nt.ntSuccess(all_st)) return StatBasicOutcome{ err_code: ntStatusToWin32(all_st) };
    const serial = queryVolumeSerialNumber(file);
    if (serial.err_code != 0) return StatBasicOutcome{ err_code: serial.err_code };
    return StatBasicOutcome{
        info: nt.FILE_STAT_BASIC_INFORMATION{
            FileId: all.InternalInformation.IndexNumber,
            CreationTime: all.BasicInformation.CreationTime,
            LastAccessTime: all.BasicInformation.LastAccessTime,
            LastWriteTime: all.BasicInformation.LastWriteTime,
            ChangeTime: all.BasicInformation.ChangeTime,
            AllocationSize: all.StandardInformation.AllocationSize,
            EndOfFile: all.StandardInformation.EndOfFile,
            FileAttributes: all.BasicInformation.FileAttributes,
            NumberOfLinks: all.StandardInformation.NumberOfLinks,
            VolumeSerialNumber: serial.serial,
        },
    };
}

fn queryStatBasicByNameOut(nt_path: *const nt.NtPath, out: *nt.FILE_STAT_BASIC_INFORMATION): NTSTATUS {
    if (!nt.hasStatBasic()) return STATUS_NOT_IMPLEMENTED;
    const rn = nt_path.rootAndName();
    let uname = nt.toUnicodeString(rn.name) ?? return nt.STATUS_NAME_TOO_LONG;
    let attrs = nt.OBJECT_ATTRIBUTES{
        Length: @sizeOf(nt.OBJECT_ATTRIBUTES),
        RootDirectory: rn.root,
        ObjectName: unsafe { &uname },
        Attributes: nt.OBJ_CASE_INSENSITIVE,
        SecurityDescriptor: null,
        SecurityQualityOfService: null,
    };
    let iosb = nt.IO_STATUS_BLOCK{};
    return unsafe {
        NtQueryInformationByName(
            &attrs, &iosb, @ptrCast(out),
            @sizeOf(nt.FILE_STAT_BASIC_INFORMATION),
            @intFromEnum(nt.FileInformationClass.FileStatBasicInformation),
        )
    };
}

fn readLinkTargetLen(file: HANDLE): LinkLenOutcome {
    let scratch = ByteScratch.alloc(reparse.MAXIMUM_REPARSE_DATA_BUFFER_SIZE);
    const fs_res = nt.fsControl(file, nt.FSCTL_GET_REPARSE_POINT, [], scratch.sliceMut());
    if (!nt.ntSuccess(fs_res.status)) return LinkLenOutcome{ err_code: ntStatusToWin32(fs_res.status) };
    const data = scratch.sliceMut()[0..fs_res.written];
    if (target := reparse.parseLinkTarget(data)) return LinkLenOutcome{ len: target.len() };
    if (reparse.isMissingSubstituteName(data)) return LinkLenOutcome{ err_code: ERROR_INVALID_DATA };
    return LinkLenOutcome{ err_code: ERROR_SYMLINK_NOT_SUPPORTED };
}

fn decodeLinkTargetInto(file: HANDLE, out_buf: []u8): LinkLenOutcome {
    let scratch = ByteScratch.alloc(reparse.MAXIMUM_REPARSE_DATA_BUFFER_SIZE);
    const fs_res = nt.fsControl(file, nt.FSCTL_GET_REPARSE_POINT, [], scratch.sliceMut());
    if (!nt.ntSuccess(fs_res.status)) return LinkLenOutcome{ err_code: ntStatusToWin32(fs_res.status) };
    const data = scratch.sliceMut()[0..fs_res.written];
    if (target := reparse.parseLinkTarget(data)) return nulTerminate(target.decode(out_buf), out_buf);
    if (reparse.isMissingSubstituteName(data)) return LinkLenOutcome{ err_code: ERROR_INVALID_DATA };
    return LinkLenOutcome{ err_code: ERROR_SYMLINK_NOT_SUPPORTED };
}

fn statHandle(file: HANDLE, follow: FollowSymlinks): StatWinOutcome {
    const basic = queryStatBasic(file);
    if (basic.err_code != 0) return StatWinOutcome{ err_code: basic.err_code };
    const is_reparse = (basic.info.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
    let link_size: usize? = null;
    if (is_reparse && follow == .No) {
        const lres = readLinkTargetLen(file);
        if (lres.err_code == 0) link_size = lres.len
        else if (lres.err_code == ERROR_INVALID_DATA) link_size = 0
        else return StatWinOutcome{ err_code: lres.err_code };
    }
    return StatWinOutcome{ stat: Stat.fromBasicInfo(basic.info, link_size) };
}

/// Fallback for a file that cannot be opened.
fn statDirectoryEntry(nt_path: *const nt.NtPath, follow: FollowSymlinks, open_error: u32): StatWinOutcome {
    const split = path_syntax.splitFileName(nt_path.fullName()) ?? return StatWinOutcome{ err_code: open_error };
    const dir_res = openSynchronous(null, split.parent, FILE_LIST_DIRECTORY, 0);
    if (!dir_res.isOk()) return StatWinOutcome{ err_code: dir_res.err_code };
    const dir_handle = dir_res.handle.asRaw();
    let entry_buf = ByteScratch.alloc(1024);
    const qst = nt.queryDirectoryEntryRaw(dir_handle, split.file_name, entry_buf.sliceMut(), .FileIdFullDirectoryInformation);
    if (!nt.ntSuccess(qst)) return StatWinOutcome{ err_code: ntStatusToWin32(qst) };
    const entry_ptr: *const FILE_ID_FULL_DIR_INFORMATION! = unsafe { @ptrCast(@alignCast(entry_buf.sliceMut().ptr)) };
    const entry = unsafe { entry_ptr.* };
    const is_reparse = (entry.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
    if (is_reparse && follow == .Yes) return StatWinOutcome{ err_code: open_error };
    const serial = queryVolumeSerialNumber(dir_handle);
    if (serial.err_code != 0) return StatWinOutcome{ err_code: serial.err_code };
    const info = nt.FILE_STAT_BASIC_INFORMATION{
        FileId: entry.FileId,
        CreationTime: entry.CreationTime,
        LastAccessTime: entry.LastAccessTime,
        LastWriteTime: entry.LastWriteTime,
        ChangeTime: entry.ChangeTime,
        AllocationSize: entry.AllocationSize,
        EndOfFile: entry.EndOfFile,
        FileAttributes: entry.FileAttributes,
        NumberOfLinks: 1,
        VolumeSerialNumber: serial.serial,
    };
    const is_link = is_reparse && reparse.isLinkTag(entry.EaSize);
    const link_size: usize? = if (is_link) 0 else null;
    return StatWinOutcome{ stat: Stat.fromBasicInfo(info, link_size) };
}

fn openAndStat(nt_path: *const nt.NtPath, follow: FollowSymlinks): StatWinOutcome {
    const rn = nt_path.rootAndName();
    const opened = openSynchronous(rn.root, rn.name, 0, follow.createOptions());
    if (opened.isOk()) {
        const res = statHandle(opened.handle.asRaw(), follow);
        if (follow == .No && (res.err_code == ERROR_SYMLINK_NOT_SUPPORTED || res.err_code == ERROR_NOT_A_REPARSE_POINT)) {
            return openAndStat(nt_path, .Yes);
        }
        return res;
    }
    if (opened.err_code == ERROR_ACCESS_DENIED || opened.err_code == ERROR_SHARING_VIOLATION) {
        return statDirectoryEntry(nt_path, follow, opened.err_code);
    }
    return StatWinOutcome{ err_code: opened.err_code };
}

fn statPath(path: []const u8, follow: FollowSymlinks): StatWinOutcome {
    let scratch = WideScratch.alloc(WIDE_PATH_CAP);
    const enc = encodeWidePathChecked(path, &scratch);
    if (enc.err_code != 0) return StatWinOutcome{ err_code: enc.err_code };
    const trimmed_len = path_syntax.lenWithoutTrailingSep(scratch.sliceMut()[0..enc.len]);
    const nt_path = nt.NtPath.init(scratch.sliceMut(), trimmed_len);
    if (!nt_path.isOk()) return StatWinOutcome{ err_code: nt_path.err_code };
    let info = nt.FILE_STAT_BASIC_INFORMATION{};
    const qst = queryStatBasicByNameOut(&nt_path, &info);
    if (nt.ntSuccess(qst) && (info.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0) {
        return StatWinOutcome{ stat: Stat.fromBasicInfo(info, null) };
    }
    if (!nt.ntSuccess(qst)) {
        const code = ntStatusToWin32(qst);
        if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND
            || code == ERROR_NOT_READY || code == ERROR_BAD_NET_NAME)
        {
            return StatWinOutcome{ err_code: code };
        }
    }
    return openAndStat(&nt_path, follow);
}

pub fn stat(path: []const u8): StatResult {
    const res = statPath(path, .Yes);
    if (res.err_code != 0) return StatResult{ err: SysError.fromWin32(res.err_code, .stat).withPath(path) };
    return StatResult{ stat: res.stat };
}

/// The `stat` of a file, or of a folder that has new times as soon as an entry is added or removed.
pub fn statWithExactTimes(path: []const u8): Stat? {
    const nt_path = resolveNtPath(path);
    if (!nt_path.isOk()) return null;
    const rn = nt_path.rootAndName();
    const opened = openSynchronous(rn.root, rn.name, 0, 0);
    if (!opened.isOk()) return null;
    const handle = opened.handle.asRaw();
    let device = FILE_FS_DEVICE_INFORMATION{};
    if (!nt.ntSuccess(queryVolumeInfoRawStruct(FILE_FS_DEVICE_INFORMATION, handle, .FileFsDeviceInformation, &device))) return null;
    let volume = FILE_FS_ATTRIBUTE_INFORMATION{};
    if (!nt.ntSuccess(queryVolumeInfoRawStruct(FILE_FS_ATTRIBUTE_INFORMATION, handle, .FileFsAttributeInformation, &volume))) return null;
    const ntfs_name: [4]u16 = ['N', 'T', 'F', 'S'];
    const refs_name: [4]u16 = ['R', 'e', 'F', 'S'];
    const fs_name = volume.FileSystemName[0..4];
    const is_exact = (device.Characteristics & FILE_REMOTE_DEVICE) == 0
        && volume.FileSystemNameLength == 8
        && (std.mem.eql(u16, fs_name, ntfs_name[0..4]) || std.mem.eql(u16, fs_name, refs_name[0..4]));
    if (!is_exact) return null;
    const sres = statHandle(handle, .Yes);
    if (sres.err_code != 0) return null;
    return sres.stat;
}

pub fn lstat(path: []const u8): StatResult {
    const res = statPath(path, .No);
    if (res.err_code != 0) return StatResult{ err: SysError.fromWin32(res.err_code, .lstat).withPath(path) };
    return StatResult{ stat: res.stat };
}

pub enum HandleKind: u8 { File, Pipe, Tty, Unknown }

fn queryHandleKind(handle: HANDLE): HandleKind {
    const ftype = unsafe { GetFileType(handle) };
    if (ftype == FILE_TYPE_CHAR) {
        const mode_res = console.mode(handle);
        return if (mode_res.err == 0) .Tty else .File;
    }
    if (ftype == FILE_TYPE_DISK) return .File;
    if (ftype == FILE_TYPE_PIPE) return .Pipe;
    return .Unknown;
}

/// Does not block behind requests in progress on `fd`. Reports a socket as `Pipe`.
pub fn guessHandle(fd: Fd): HandleKind { return queryHandleKind(fd.native()); }

pub fn fstat(fd: Fd): StatResult {
    const handle = checkHandle(fd) ?? return StatResult{ err: SysError.fromWin32(ERROR_INVALID_HANDLE, .fstat).withFd(fd) };
    const hkind = queryHandleKind(handle);
    if (hkind == .File) {
        const res = statHandle(handle, .Yes);
        if (res.err_code != 0) return StatResult{ err: SysError.fromWin32(res.err_code, .fstat).withFd(fd) };
        return StatResult{ stat: res.stat };
    }
    if (hkind == .Unknown) return StatResult{ err: SysError.fromWin32(ERROR_INVALID_HANDLE, .fstat).withFd(fd) };
    let st = if (hkind == .Pipe) Stat.newDevice(S_IFIFO, FILE_DEVICE_NAMED_PIPE) else Stat.newDevice(S_IFCHR, FILE_DEVICE_CONSOLE);
    st.st_ino = unsafe { @as(u64, @intFromPtr(handle)) };
    return StatResult{ stat: st };
}

fn copyCheckSourceCallback(
    total_size: i64, total_transferred: i64, stream_size: i64, stream_transferred: i64,
    stream_number: u32, reason: u32, source: HANDLE, dest: HANDLE, expected_ptr: *!?,
) callconv(.c): u32 {
    * = total_size;
    * = total_transferred;
    * = stream_size;
    * = stream_transferred;
    * = stream_number;
    * = reason;
    const PROGRESS_STOP: u32 = 2;
    const PROGRESS_QUIET: u32 = 3;
    const ep = expected_ptr ?? return PROGRESS_STOP;
    const expected: *const Stat! = unsafe { @ptrCast(@alignCast(ep)) };
    const res = statHandle(source, .Yes);
    if (res.err_code == 0 && res.stat.isSameFile(unsafe { expected.* })) return PROGRESS_QUIET;
    const basic = newBasicInfo(0);
    * = setFileInfoRawStruct(FILE_BASIC_INFORMATION, dest, .FileBasicInformation, &basic);
    return PROGRESS_STOP;
}

/// `CopyFileW` that leaves `dest` without content and fails with `ERROR_OPERATION_ABORTED` if `source` is not `expected`.
pub fn copyExpectedFile(source: []const u16, dest: []const u16, expected: *const Stat): u32 {
    let src_buf = WideScratch.alloc(source.len + 1);
    let dst_buf = WideScratch.alloc(dest.len + 1);
    let s = src_buf.sliceMut();
    let d = dst_buf.sliceMut();
    @memcpy(s[0..source.len], source);
    s[source.len] = 0;
    @memcpy(d[0..dest.len], dest);
    d[dest.len] = 0;
    const rc = unsafe {
        CopyFileExW(s.ptr, d.ptr, &copyCheckSourceCallback, @ptrCast(@constCast(expected)), null, 0)
    };
    const code = checkWin32Bool(rc);
    return if (code == ERROR_REQUEST_ABORTED) ERROR_OPERATION_ABORTED else code;
}

pub struct StatFS {
    f_type: u64 = 0, f_bsize: u64 = 0, f_blocks: u64 = 0,
    f_bfree: u64 = 0, f_bavail: u64 = 0, f_files: u64 = 0, f_ffree: u64 = 0,
}

pub fn statfs(path: []const u8): StatFSResult {
    const nt_path = resolveNtPath(path);
    if (!nt_path.isOk()) return StatFSResult{ err: SysError.fromWin32(nt_path.err_code, .statfs).withPath(path) };
    const opts = FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_FREE_SPACE_QUERY;
    const rn = nt_path.rootAndName();
    let dir = openExisting(rn.root, rn.name, SYNCHRONIZE, opts);
    if (!dir.isOk() && dir.status == STATUS_NOT_A_DIRECTORY) {
        if (parent_path := path_syntax.parent(nt_path.fullName())) {
            dir = openExisting(null, parent_path, SYNCHRONIZE, opts);
        }
    }
    if (!dir.isOk()) return StatFSResult{ err: SysError.fromWin32(ntStatusToWin32(dir.status), .statfs).withPath(path) };
    let info = FILE_FS_SIZE_INFORMATION{};
    const qst = queryVolumeInfoRawStruct(FILE_FS_SIZE_INFORMATION, dir.handle.asRaw(), .FileFsSizeInformation, &info);
    if (!nt.ntSuccess(qst)) return StatFSResult{ err: SysError.fromWin32(ntStatusToWin32(qst), .statfs).withPath(path) };
    return StatFSResult{
        statfs: StatFS{
            f_bsize: @as(u64, info.BytesPerSector) * @as(u64, info.SectorsPerAllocationUnit),
            f_blocks: @bitCast(info.TotalAllocationUnits),
            f_bfree: @bitCast(info.AvailableAllocationUnits),
            f_bavail: @bitCast(info.AvailableAllocationUnits),
        },
    };
}

// ── directories / links ─────────────────────────────────────────────────────

pub fn mkdir(path: []const u8, mode: Mode): VoidResult {
    * = mode;
    let scratch = WideScratch.alloc(WIDE_PATH_CAP);
    const enc = encodeWidePathChecked(path, &scratch);
    if (enc.err_code != 0) return VoidResult{ err: SysError.fromWin32(enc.err_code, .mkdir).withPath(path) };
    let code = checkWin32Bool(unsafe { CreateDirectoryW(scratch.sliceMut().ptr, null) });
    if (code == ERROR_INVALID_NAME || code == ERROR_DIRECTORY) code = ERROR_INVALID_PARAMETER;
    if (code != 0) return VoidResult{ err: SysError.fromWin32(code, .mkdir).withPath(path) };
    return VoidResult{};
}

/// `template` ends with six placeholder bytes and a NUL.
pub fn mkdtemp(template: []u8, fill_random: FillRandomFn): SizeResult {
    const CHARSET: []const u8 = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    const MAX_ATTEMPTS: u32 = 1000;
    let len: usize = 0;
    while (len < template.len && template[len] != 0) : (len += 1) {}
    if (len < 6) return SizeResult{ err: SysError.fromWin32(ERROR_INVALID_PARAMETER, .mkdtemp).withPath(template[0..len]) };
    let scratch = WideScratch.alloc(WIDE_PATH_CAP);
    let last_code: u32 = 0;
    let attempt: u32 = 0;
    while (attempt < MAX_ATTEMPTS) : (attempt += 1) {
        let rand_bytes: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        fill_random(rand_bytes[0..8]);
        let random: u64 = std.mem.readInt(u64, &rand_bytes, .little);
        let idx: usize = len - 6;
        while (idx < len) : (idx += 1) {
            template[idx] = CHARSET[@as(usize, @intCast(random % 62))];
            random /= 62;
        }
        const enc = encodeWidePathChecked(template[0..len], &scratch);
        if (enc.err_code != 0) { last_code = enc.err_code; break; }
        last_code = checkWin32Bool(unsafe { CreateDirectoryW(scratch.sliceMut().ptr, null) });
        if (last_code != ERROR_ALREADY_EXISTS) break;
    }
    if (last_code != 0) return SizeResult{ err: SysError.fromWin32(last_code, .mkdtemp).withPath(template[0..len]) };
    return SizeResult{ value: len };
}

fn newBasicInfo(attributes: u32): FILE_BASIC_INFORMATION {
    return FILE_BASIC_INFORMATION{ FileAttributes: if (attributes == 0) FILE_ATTRIBUTE_NORMAL else attributes };
}

fn setDeletePending(file: HANDLE): NTSTATUS {
    const disp = FILE_DISPOSITION_INFORMATION{ DeleteFile: 1 };
    return setFileInfoRawStruct(FILE_DISPOSITION_INFORMATION, file, .FileDispositionInformation, &disp);
}

pub fn deleteByHandle(file: *const OwnedHandle): u32 {
    const handle = file.asRaw();
    const disp_ex = FILE_DISPOSITION_INFORMATION_EX{ Flags: DELETE_AT_CLOSE };
    const ex_code = ntStatusToWin32(setFileInfoRawStruct(FILE_DISPOSITION_INFORMATION_EX, handle, .FileDispositionInformationEx, &disp_ex));
    if (ex_code != ERROR_NOT_SUPPORTED && ex_code != ERROR_INVALID_PARAMETER && ex_code != ERROR_INVALID_FUNCTION) {
        return ex_code;
    }
    const del_st = setDeletePending(handle);
    if (del_st != STATUS_CANNOT_DELETE) return ntStatusToWin32(del_st);
    const reopened = openSynchronous(handle, [], FILE_WRITE_ATTRIBUTES, FILE_OPEN_REPARSE_POINT);
    if (!reopened.isOk()) return reopened.err_code;
    const rhandle = reopened.handle.asRaw();
    let old_basic = FILE_BASIC_INFORMATION{};
    const qst = queryFileInfoRawStruct(FILE_BASIC_INFORMATION, rhandle, .FileBasicInformation, &old_basic);
    if (!nt.ntSuccess(qst)) return ntStatusToWin32(qst);
    const new_info = newBasicInfo(old_basic.FileAttributes & ~FILE_ATTRIBUTE_READONLY);
    const set_st = setFileInfoRawStruct(FILE_BASIC_INFORMATION, rhandle, .FileBasicInformation, &new_info);
    if (!nt.ntSuccess(set_st)) return ntStatusToWin32(set_st);
    const del2_st = setDeletePending(handle);
    if (!nt.ntSuccess(del2_st)) {
        const restore_info = newBasicInfo(old_basic.FileAttributes);
        * = setFileInfoRawStruct(FILE_BASIC_INFORMATION, rhandle, .FileBasicInformation, &restore_info);
        return ntStatusToWin32(del2_st);
    }
    return 0;
}

/// What `deleteByHandle` would answer. Windows refuses the last link of a running program or loaded library.
pub fn canBeDeleted(file: *const OwnedHandle): bool {
    const handle = file.asRaw();
    const set_del = FILE_DISPOSITION_INFORMATION_EX{ Flags: DELETE_AT_CLOSE };
    const clear_del = FILE_DISPOSITION_INFORMATION_EX{ Flags: 0 };
    if (!nt.ntSuccess(setFileInfoRawStruct(FILE_DISPOSITION_INFORMATION_EX, handle, .FileDispositionInformationEx, &set_del))) return false;
    return nt.ntSuccess(setFileInfoRawStruct(FILE_DISPOSITION_INFORMATION_EX, handle, .FileDispositionInformationEx, &clear_del));
}

/// For a handle that doesn't share deletion. The path isn't looked up again.
pub fn reopenAndDelete(move file: OwnedHandle): u32 {
    const without_access = openSynchronous(file.asRaw(), [], 0, FILE_OPEN_REPARSE_POINT);
    if (!without_access.isOk()) return without_access.err_code;
    drop(file);
    const for_del = openSynchronous(without_access.handle.asRaw(), [], DELETE_ACCESS, FILE_OPEN_REPARSE_POINT);
    if (!for_del.isOk()) return for_del.err_code;
    return deleteByHandle(&for_del.handle);
}

/// Returns the attributes too: `dir::$INDEX_ALLOCATION` can get past `FILE_NON_DIRECTORY_FILE`.
fn openForDelete(nt_path: *const nt.NtPath): DeleteOpenOutcome {
    const rn = nt_path.rootAndName();
    let opened = openSynchronous(rn.root, rn.name, DELETE_ACCESS, FILE_OPEN_REPARSE_POINT);
    if (!opened.isOk()) return DeleteOpenOutcome{ err_code: opened.err_code };
    let info = BY_HANDLE_FILE_INFORMATION{};
    const code = checkWin32Bool(unsafe { GetFileInformationByHandle(opened.handle.asRaw(), &info) });
    if (code != 0) return DeleteOpenOutcome{ err_code: code };
    return DeleteOpenOutcome{ handle: move opened.handle, attributes: info.dwFileAttributes };
}

pub fn isDeletePending(file: HANDLE): bool? {
    let info = FILE_STANDARD_INFORMATION{};
    const st = queryFileInfoRawStruct(FILE_STANDARD_INFORMATION, file, .FileStandardInformation, &info);
    if (!nt.ntSuccess(st)) return null;
    return info.DeletePending != 0;
}

pub fn unlink(path: []const u8): VoidResult {
    const nt_path = resolveNtPath(path);
    if (!nt_path.isOk()) return VoidResult{ err: SysError.fromWin32(nt_path.err_code, .unlink).withPath(path) };
    const opened = openForDelete(&nt_path);
    if (!opened.isOk()) return VoidResult{ err: SysError.fromWin32(opened.err_code, .unlink).withPath(path) };
    if ((opened.attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        if ((opened.attributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0) {
            return VoidResult{ err: SysError.fromWin32(ERROR_ACCESS_DENIED, .unlink).withPath(path) };
        }
        const lres = readLinkTargetLen(opened.handle.asRaw());
        if (lres.err_code != 0 && lres.err_code != ERROR_INVALID_DATA) {
            const mapped = if (lres.err_code == ERROR_SYMLINK_NOT_SUPPORTED) ERROR_ACCESS_DENIED else lres.err_code;
            return VoidResult{ err: SysError.fromWin32(mapped, .unlink).withPath(path) };
        }
    }
    const del_code = deleteByHandle(&opened.handle);
    if (del_code != 0) return VoidResult{ err: SysError.fromWin32(del_code, .unlink).withPath(path) };
    return VoidResult{};
}

fn removeDirectory(nt_path: *const nt.NtPath): u32 {
    const opened = openForDelete(nt_path);
    if (!opened.isOk()) return opened.err_code;
    if ((opened.attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) return ERROR_DIRECTORY;
    return deleteByHandle(&opened.handle);
}

pub fn rmdir(path: []const u8): VoidResult {
    const nt_path = resolveNtPath(path);
    if (!nt_path.isOk()) return VoidResult{ err: SysError.fromWin32(nt_path.err_code, .rmdir).withPath(path) };
    const code = removeDirectory(&nt_path);
    if (code != 0) return VoidResult{ err: SysError.fromWin32(code, .rmdir).withPath(path) };
    return VoidResult{};
}

fn encodeWidePair(a: []const u8, b: []const u8, wa: *WideScratch, wb: *WideScratch): u32 {
    const ea = encodeWidePathChecked(a, wa);
    if (ea.err_code != 0) return ea.err_code;
    return encodeWidePathChecked(b, wb).err_code;
}

pub fn rename(src_path: []const u8, dst_path: []const u8): VoidResult {
    let w_src = WideScratch.alloc(WIDE_PATH_CAP);
    let w_dst = WideScratch.alloc(WIDE_PATH_CAP);
    let code = encodeWidePair(src_path, dst_path, &w_src, &w_dst);
    if (code == 0) code = checkWin32Bool(unsafe { MoveFileExW(w_src.sliceMut().ptr, w_dst.sliceMut().ptr, MOVEFILE_REPLACE_EXISTING) });
    if (code != 0) return VoidResult{ err: SysError.fromWin32(code, .rename).withPath(src_path).withDest(dst_path) };
    return VoidResult{};
}

pub fn link(src_path: []const u8, dst_path: []const u8): VoidResult {
    let w_src = WideScratch.alloc(WIDE_PATH_CAP);
    let w_dst = WideScratch.alloc(WIDE_PATH_CAP);
    let code = encodeWidePair(src_path, dst_path, &w_src, &w_dst);
    if (code == 0) code = checkWin32Bool(unsafe { CreateHardLinkW(w_dst.sliceMut().ptr, w_src.sliceMut().ptr, null) });
    if (code != 0) return VoidResult{ err: SysError.fromWin32(code, .link).withPath(src_path).withDest(dst_path) };
    return VoidResult{};
}

fn createSymlink(target: []const u8, link_path: []const u8, flags: u32): VoidResult {
    let w_target = WideScratch.alloc(WIDE_PATH_CAP);
    let w_link = WideScratch.alloc(WIDE_PATH_CAP);
    let code = encodeWidePair(target, link_path, &w_target, &w_link);
    if (code == 0) {
        const rc = unsafe { CreateSymbolicLinkW(w_link.sliceMut().ptr, w_target.sliceMut().ptr, flags | SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE) };
        if (rc == 0) code = lastWin32Error();
    }
    if (code != 0) return VoidResult{ err: SysError.fromWin32(code, .symlink).withPath(target).withDest(link_path) };
    return VoidResult{};
}

/// Creates a file symlink.
pub fn symlink(target: []const u8, link_path: []const u8): VoidResult { return createSymlink(target, link_path, 0); }
pub fn symlinkDir(target: []const u8, link_path: []const u8): VoidResult { return createSymlink(target, link_path, SYMBOLIC_LINK_FLAG_DIRECTORY); }

/// `target` must be absolute.
pub fn createJunction(target: []const u8, link_path: []const u8): VoidResult {
    const nt_path = resolveNtPath(link_path);
    if (!nt_path.isOk()) return VoidResult{ err: SysError.fromWin32(nt_path.err_code, .symlink).withPath(target).withDest(link_path) };
    let w_target = WideScratch.alloc(WIDE_PATH_CAP);
    const enc_t = encodeWidePathChecked(target, &w_target);
    if (enc_t.err_code != 0) return VoidResult{ err: SysError.fromWin32(enc_t.err_code, .symlink).withPath(target).withDest(link_path) };
    const reparse_data = reparse.encodeJunction(w_target.sliceMut()[0..enc_t.len]) catch |e| {
        const code: u32 = if (e == error.RelativeTarget) ERROR_INVALID_PARAMETER else ERROR_FILENAME_EXCED_RANGE;
        return VoidResult{ err: SysError.fromWin32(code, .symlink).withPath(target).withDest(link_path) };
    };
    const rn = nt_path.rootAndName();
    let dir = ntCreateFile(rn.root, rn.name, NtCreateFileOptions{
        access_mask: GENERIC_WRITE | SYNCHRONIZE,
        disposition: FILE_CREATE,
        options: FILE_DIRECTORY_FILE | FILE_OPEN_REPARSE_POINT | FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_BACKUP_INTENT,
        attributes: FILE_ATTRIBUTE_NORMAL,
        sharing_mode: 0,
    });
    if (!dir.isOk()) return VoidResult{ err: SysError.fromWin32(ntStatusToWin32(dir.status), .symlink).withPath(target).withDest(link_path) };
    const set_st = nt.setReparsePoint(dir.handle.asRaw(), reparse_data.slice());
    // The WSL share cannot delete a directory through the handle that created it.
    drop(dir);
    if (!nt.ntSuccess(set_st)) {
        * = removeDirectory(&nt_path);
        return VoidResult{ err: SysError.fromWin32(ntStatusToWin32(set_st), .symlink).withPath(target).withDest(link_path) };
    }
    return VoidResult{};
}

/// `len` is `null` if the text did not fit in `buf`.
fn nulTerminate(len_opt: usize?, buf: []u8): LinkLenOutcome {
    if (len := len_opt) {
        if (len < buf.len) {
            buf[len] = 0;
            return LinkLenOutcome{ len: len };
        }
    }
    return LinkLenOutcome{ err_code: ERROR_FILENAME_EXCED_RANGE };
}

/// NUL-terminates the target in `buf`.
pub fn readlink(path: []const u8, buf: []u8): SizeResult {
    const nt_path = resolveNtPath(path);
    if (!nt_path.isOk()) return SizeResult{ err: SysError.fromWin32(nt_path.err_code, .readlink).withPath(path) };
    const rn = nt_path.rootAndName();
    const opened = openSynchronous(rn.root, rn.name, 0, FILE_OPEN_REPARSE_POINT);
    if (!opened.isOk()) return SizeResult{ err: SysError.fromWin32(opened.err_code, .readlink).withPath(path) };
    let res = decodeLinkTargetInto(opened.handle.asRaw(), buf);
    if (res.err_code == ERROR_NOT_A_REPARSE_POINT) res.err_code = ERROR_INVALID_PARAMETER;
    if (res.err_code != 0) return SizeResult{ err: SysError.fromWin32(res.err_code, .readlink).withPath(path) };
    return SizeResult{ value: res.len };
}

pub fn realpath(path: []const u8, buf: []u8): SizeResult {
    const nt_path = resolveNtPath(path);
    if (!nt_path.isOk()) return SizeResult{ err: SysError.fromWin32(nt_path.err_code, .realpath).withPath(path) };
    const rn = nt_path.rootAndName();
    const opened = openSynchronous(rn.root, rn.name, 0, 0);
    if (!opened.isOk()) return SizeResult{ err: SysError.fromWin32(opened.err_code, .realpath).withPath(path) };
    let wide = WideScratch.alloc(WIDE_PATH_CAP);
    let wslice = wide.sliceMut();
    const wlen = unsafe { GetFinalPathNameByHandleW(opened.handle.asRaw(), wslice.ptr, @intCast(wslice.len), VOLUME_NAME_DOS) };
    if (wlen == 0 || @as(usize, wlen) >= wslice.len) {
        const code: u32 = if (wlen == 0) lastWin32Error() else ERROR_FILENAME_EXCED_RANGE;
        return SizeResult{ err: SysError.fromWin32(code, .realpath).withPath(path) };
    }
    const final_path = path_syntax.stripVerbatimPrefix(wslice[0..@as(usize, wlen)]) ?? {
        return SizeResult{ err: SysError.fromWin32(ERROR_INVALID_HANDLE, .realpath).withPath(path) };
    };
    const decoded = nulTerminate(wtf16.decode(final_path, buf), buf);
    if (decoded.err_code != 0) return SizeResult{ err: SysError.fromWin32(decoded.err_code, .realpath).withPath(path) };
    return SizeResult{ value: decoded.len };
}

/// The path of `file` below `\Device`, which does not depend on where its volume is mounted.
pub fn devicePath(file: HANDLE): wtf16.OwnedBytes? {
    let wide = WideScratch.alloc(WIDE_PATH_CAP);
    let wslice = wide.sliceMut();
    const wlen = unsafe { GetFinalPathNameByHandleW(file, wslice.ptr, @intCast(wslice.len), VOLUME_NAME_NT) };
    if (wlen == 0 || @as(usize, wlen) >= wslice.len) return null;
    return wtf16.decodeUntilNul(wslice[0..@as(usize, wlen)]);
}

// ── attributes ──────────────────────────────────────────────────────────────

fn computeAttributes(mode: Mode, attributes: u32): u32 {
    return if ((mode & S_IWUSR) == 0) (attributes | FILE_ATTRIBUTE_READONLY) else (attributes & ~FILE_ATTRIBUTE_READONLY);
}

/// Does not follow symlinks.
pub fn chmod(path: []const u8, mode: Mode): VoidResult {
    let scratch = WideScratch.alloc(WIDE_PATH_CAP);
    const enc = encodeWidePathChecked(path, &scratch);
    if (enc.err_code != 0) return VoidResult{ err: SysError.fromWin32(enc.err_code, .chmod).withPath(path) };
    const attrs = unsafe { GetFileAttributesW(scratch.sliceMut().ptr) };
    if (attrs == INVALID_FILE_ATTRIBUTES) return VoidResult{ err: SysError.fromWin32(lastWin32Error(), .chmod).withPath(path) };
    const code = checkWin32Bool(unsafe { SetFileAttributesW(scratch.sliceMut().ptr, computeAttributes(mode, attrs)) });
    if (code != 0) return VoidResult{ err: SysError.fromWin32(code, .chmod).withPath(path) };
    return VoidResult{};
}

fn fchmodSetMode(file: HANDLE, mode: Mode, preserve_ctime: bool): NTSTATUS {
    let old_info = FILE_BASIC_INFORMATION{};
    const qst = queryFileInfoRawStruct(FILE_BASIC_INFORMATION, file, .FileBasicInformation, &old_info);
    if (!nt.ntSuccess(qst)) return qst;
    if ((old_info.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) return STATUS_FILE_IS_A_DIRECTORY;
    let new_info = newBasicInfo(computeAttributes(mode, old_info.FileAttributes));
    new_info.ChangeTime = if (preserve_ctime) old_info.ChangeTime else 0;
    return setFileInfoRawStruct(FILE_BASIC_INFORMATION, file, .FileBasicInformation, &new_info);
}

fn isFchmodFallbackStatus(st: NTSTATUS): bool {
    return st == STATUS_NO_SUCH_FILE || st == STATUS_OBJECT_NAME_INVALID
        || st == STATUS_OBJECT_NAME_NOT_FOUND || st == STATUS_OBJECT_PATH_NOT_FOUND
        || st == STATUS_SHARING_VIOLATION || st == STATUS_DELETE_PENDING || st == STATUS_FILE_DELETED;
}

pub fn fchmod(fd: Fd, mode: Mode): VoidResult {
    const file = checkHandle(fd) ?? return VoidResult{ err: SysError.fromWin32(ERROR_INVALID_HANDLE, .fchmod).withFd(fd) };
    const access = FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES | SYNCHRONIZE;
    const opts = FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT;
    const reopened = openExisting(file, [], access, opts);
    let final_st: NTSTATUS = STATUS_SUCCESS;
    if (reopened.isOk()) {
        final_st = fchmodSetMode(reopened.handle.asRaw(), mode, true);
    } else if (isFchmodFallbackStatus(reopened.status) && isDiskFile(fd)) {
        const direct_st = fchmodSetMode(file, mode, false);
        final_st = if (nt.ntSuccess(direct_st)) STATUS_SUCCESS else reopened.status;
    } else {
        final_st = reopened.status;
    }
    if (!nt.ntSuccess(final_st)) return VoidResult{ err: SysError.fromWin32(ntStatusToWin32(final_st), .fchmod).withFd(fd) };
    return VoidResult{};
}

/// `null` unless `fd` is unbuffered (whole sectors only) or overlapped (no position, so writes append).
pub fn reopenBuffered(fd: Fd, flags: i32): OptFdResult {
    const SYNCHRONOUS_IO: u32 = nt.FILE_SYNCHRONOUS_IO_ALERT | FILE_SYNCHRONOUS_IO_NONALERT;
    const file = checkHandle(fd) ?? return OptFdResult{ err: SysError.fromWin32(ERROR_INVALID_HANDLE, .open).withFd(fd) };
    let mode_info = nt.FILE_MODE_INFORMATION{};
    const mst = queryFileInfoRawStruct(nt.FILE_MODE_INFORMATION, file, .FileModeInformation, &mode_info);
    if (!nt.ntSuccess(mst)) return OptFdResult{ err: SysError.fromWin32(ntStatusToWin32(mst), .open).withFd(fd) };
    const mode = mode_info.Mode;
    const is_overlapped = (mode & SYNCHRONOUS_IO) == 0;
    if (!is_overlapped && (mode & FILE_NO_INTERMEDIATE_BUFFERING) == 0) return OptFdResult{ fd: null };
    let granted = FILE_ACCESS_INFORMATION{};
    const ast = queryFileInfoRawStruct(FILE_ACCESS_INFORMATION, file, .FileAccessInformation, &granted);
    if (!nt.ntSuccess(ast)) return OptFdResult{ err: SysError.fromWin32(ntStatusToWin32(ast), .open).withFd(fd) };
    const want_access: u32 = if ((flags & O_ACCMODE) == open_flags.O_RDONLY) FILE_READ_DATA else (FILE_WRITE_DATA | FILE_APPEND_DATA);
    let access = granted.AccessFlags & want_access;
    if (is_overlapped && (access & FILE_WRITE_DATA) != 0) access = FILE_APPEND_DATA;
    const opts = FILE_NON_DIRECTORY_FILE | (mode & FILE_WRITE_THROUGH);
    let reopened = openSynchronous(file, [], access, opts);
    if (!reopened.isOk()) return OptFdResult{ err: SysError.fromWin32(reopened.err_code, .open).withFd(fd) };
    let pos = FILE_POSITION_INFORMATION{};
    const pst = queryFileInfoRawStruct(FILE_POSITION_INFORMATION, file, .FilePositionInformation, &pos);
    if (!nt.ntSuccess(pst)) return OptFdResult{ err: SysError.fromWin32(ntStatusToWin32(pst), .open).withFd(fd) };
    const spst = setFileInfoRawStruct(FILE_POSITION_INFORMATION, reopened.handle.asRaw(), .FilePositionInformation, &pos);
    if (!nt.ntSuccess(spst)) return OptFdResult{ err: SysError.fromWin32(ntStatusToWin32(spst), .open).withFd(fd) };
    return OptFdResult{ fd: Fd.fromSystem(reopened.handle.intoRaw()) };
}

pub fn chown(path: []const u8, uid: u32, gid: u32): VoidResult { * = path; * = uid; * = gid; return VoidResult{}; }
pub fn lchown(path: []const u8, uid: u32, gid: u32): VoidResult { * = path; * = uid; * = gid; return VoidResult{}; }
pub fn fchown(fd: Fd, uid: u32, gid: u32): VoidResult { * = fd; * = uid; * = gid; return VoidResult{}; }

fn setTimes(file: HANDLE, atime: TimeLike, mtime: TimeLike): u32 {
    const a_ft = file_time.fromUnixTime(atime.sec, atime.nsec) ?? return ERROR_INVALID_PARAMETER;
    const m_ft = file_time.fromUnixTime(mtime.sec, mtime.nsec) ?? return ERROR_INVALID_PARAMETER;
    const times = FILE_BASIC_INFORMATION{ LastAccessTime: a_ft, LastWriteTime: m_ft };
    return ntStatusToWin32(setFileInfoRawStruct(FILE_BASIC_INFORMATION, file, .FileBasicInformation, &times));
}

fn setPathTimes(path: []const u8, atime: TimeLike, mtime: TimeLike, follow: FollowSymlinks): u32 {
    const nt_path = resolveNtPath(path);
    if (!nt_path.isOk()) return nt_path.err_code;
    const rn = nt_path.rootAndName();
    const opened = openSynchronous(rn.root, rn.name, FILE_WRITE_ATTRIBUTES, follow.createOptions());
    if (!opened.isOk()) return opened.err_code;
    return setTimes(opened.handle.asRaw(), atime, mtime);
}

pub fn utimens(path: []const u8, atime: TimeLike, mtime: TimeLike): VoidResult {
    const code = setPathTimes(path, atime, mtime, .Yes);
    if (code != 0) return VoidResult{ err: SysError.fromWin32(code, .utime).withPath(path) };
    return VoidResult{};
}

pub fn lutimens(path: []const u8, atime: TimeLike, mtime: TimeLike): VoidResult {
    const code = setPathTimes(path, atime, mtime, .No);
    if (code != 0) return VoidResult{ err: SysError.fromWin32(code, .lutime).withPath(path) };
    return VoidResult{};
}

pub fn futimens(fd: Fd, atime: TimeLike, mtime: TimeLike): VoidResult {
    const handle = checkHandle(fd) ?? return VoidResult{ err: SysError.fromWin32(ERROR_INVALID_HANDLE, .futime).withFd(fd) };
    const code = setTimes(handle, atime, mtime);
    if (code != 0) return VoidResult{ err: SysError.fromWin32(code, .futime).withFd(fd) };
    return VoidResult{};
}
