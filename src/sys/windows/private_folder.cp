// Source: bun-v1.5.0 src/sys/windows/private_folder.rs | Eco: decouple
//! What `mkdir` with mode 0700 and a look at `st_uid` and `st_mode` are on POSIX, and the folder for temporary files.

import nt from "./nt.cp";
import user from "./user.cp";
import wtf16 from "../windows_format/wtf16.cp";

pub type BOOL = i32;
pub type DWORD = u32;
pub type HANDLE = *!?;
pub type PSID = *!?;
pub type LPCWSTR = ([*:0]const u16!)?;
pub type LPCSTR = ([*:0]const u8!)?;

const TOKEN_USER: i32 = 1;
const TOKEN_APP_CONTAINER_SID: i32 = 31;
const OWNER_AND_DACL: DWORD = 1 | 4;
const SDDL_REVISION_1: DWORD = 1;
const CREATOR_OWNER: i32 = 3;
const LOCAL_SYSTEM: i32 = 22;
const BUILTIN_ADMINISTRATORS: i32 = 26;
const CREATOR_OWNER_RIGHTS: i32 = 71;
const ACCESS_ALLOWED_ACE: u8 = 0;
const ACCESS_ALLOWED_CALLBACK_ACE: u8 = 9;
/// `ACCESS_DENIED_ACE_TYPE` and its object, callback and callback object kinds.
const ACCESS_DENIED_ACES: [4]u8 = [1, 6, 10, 12];

const INHERIT_ONLY_ACE: u8 = 0x8;

const FILE_LIST_DIRECTORY: DWORD = 0x0001;
const FILE_ADD_FILE: DWORD = 0x0002;
const FILE_ADD_SUBDIRECTORY: DWORD = 0x0004;
const FILE_WRITE_EA: DWORD = 0x0010;
const FILE_DELETE_CHILD: DWORD = 0x0040;
const FILE_READ_ATTRIBUTES: DWORD = 0x0080;
const FILE_WRITE_ATTRIBUTES: DWORD = 0x0100;
const DELETE_ACCESS: DWORD = 0x0001_0000;
const READ_CONTROL: DWORD = 0x0002_0000;
const WRITE_DAC: DWORD = 0x0004_0000;
const WRITE_OWNER: DWORD = 0x0008_0000;
const SYNCHRONIZE: DWORD = 0x0010_0000;
const GENERIC_ALL: DWORD = 0x1000_0000;
const GENERIC_WRITE: DWORD = 0x4000_0000;

const FILE_SHARE_READ: DWORD = 0x1;
const FILE_SHARE_WRITE: DWORD = 0x2;
const FILE_SHARE_DELETE: DWORD = 0x4;
/// While a folder is open this way, nobody can rename or remove it, nor rename one that it is in.
const SHARE_ALL_BUT_DELETION: DWORD = FILE_SHARE_READ | FILE_SHARE_WRITE;

const OPEN_EXISTING: DWORD = 3;
const FILE_ATTRIBUTE_DIRECTORY: DWORD = 0x0010;
const FILE_ATTRIBUTE_NORMAL: DWORD = 0x0080;
const FILE_ATTRIBUTE_REPARSE_POINT: DWORD = 0x0400;
const FILE_FLAG_OPEN_REPARSE_POINT: DWORD = 0x0020_0000;
const FILE_FLAG_BACKUP_SEMANTICS: DWORD = 0x0200_0000;

const FILE_OPEN: u32 = 1;
const FILE_CREATE: u32 = 2;
const FILE_OPEN_IF: u32 = 3;
const FILE_DIRECTORY_FILE: u32 = 0x0000_0001;
const FILE_OPEN_REPARSE_POINT: u32 = 0x0020_0000;
const FILE_SYNCHRONOUS_IO_NONALERT: u32 = 0x0000_0020;

const HANDLE_FLAG_INHERIT: DWORD = 0x0000_0001;
const DUPLICATE_SAME_ACCESS: DWORD = 0x0000_0002;
const VOLUME_NAME_DOS: DWORD = 0x0;
const VOLUME_NAME_NONE: DWORD = 0x4;
const ERROR_ALREADY_EXISTS: DWORD = 183;
const MAX_LINKS: u32 = 63;
const W_PATH_BUF_CAP: usize = 32768;

/// What only trusted accounts are to have.
struct Rights {
    mask: DWORD,
    /// Whether an entry counts that is only for what is made in the folder.
    counts_inherit_only: bool,
}

const ANY_RIGHT: Rights = Rights{
    mask: 0xFFFF_FFFF,
    counts_inherit_only: true,
};
/// To rename or remove what others have in a folder.
const RIGHTS_TO_REPLACE_ENTRIES: Rights = Rights{
    mask: FILE_DELETE_CHILD | WRITE_DAC | WRITE_OWNER | GENERIC_ALL,
    counts_inherit_only: false,
};
/// The same, or to rename or remove the folder itself.
const RIGHTS_TO_REPLACE: Rights = Rights{
    mask: RIGHTS_TO_REPLACE_ENTRIES.mask | DELETE_ACCESS,
    counts_inherit_only: false,
};
/// To change a folder, what is in it or who can access it.
const RIGHTS_TO_CHANGE: Rights = Rights{
    mask: RIGHTS_TO_REPLACE_ENTRIES.mask
        | FILE_ADD_FILE
        | FILE_ADD_SUBDIRECTORY
        | FILE_WRITE_EA
        | FILE_WRITE_ATTRIBUTES
        | DELETE_ACCESS
        | GENERIC_WRITE,
    counts_inherit_only: true,
};

@c struct ServiceSid {
    revision: u8,
    count: u8,
    authority: [6]u8,
    numbers: [6]u32,
}

/// Owns the folders of Windows.
const TRUSTED_INSTALLER: ServiceSid = ServiceSid{
    revision: 1,
    count: 6,
    authority: [0, 0, 0, 0, 0, 5],
    numbers: [
        80,
        956_008_885,
        3_418_522_649,
        1_831_038_044,
        1_853_292_631,
        2_271_478_464,
    ],
};

@c struct Acl {
    revision: u8 = 0,
    padding: u8 = 0,
    size: u16 = 0,
    count: u16 = 0,
}

@c struct Ace {
    kind: u8 = 0,
    flags: u8 = 0,
    size: u16 = 0,
    mask: u32 = 0,
    sid: u32 = 0,
}

@c struct FILETIME {
    dwLowDateTime: DWORD = 0,
    dwHighDateTime: DWORD = 0,
}

@c struct BY_HANDLE_FILE_INFORMATION {
    dwFileAttributes: DWORD = 0,
    ftCreationTime: FILETIME = FILETIME{},
    ftLastAccessTime: FILETIME = FILETIME{},
    ftLastWriteTime: FILETIME = FILETIME{},
    dwVolumeSerialNumber: DWORD = 0,
    nFileSizeHigh: DWORD = 0,
    nFileSizeLow: DWORD = 0,
    nNumberOfLinks: DWORD = 0,
    nFileIndexHigh: DWORD = 0,
    nFileIndexLow: DWORD = 0,
}

@c struct FILE_DISPOSITION_INFORMATION {
    DeleteFile: u8 = 0,
}

@c struct FILE_DIRECTORY_INFORMATION {
    NextEntryOffset: u32 = 0,
    FileIndex: u32 = 0,
    CreationTime: i64 = 0,
    LastAccessTime: i64 = 0,
    LastWriteTime: i64 = 0,
    ChangeTime: i64 = 0,
    EndOfFile: i64 = 0,
    AllocationSize: i64 = 0,
    FileAttributes: u32 = 0,
    FileNameLength: u32 = 0,
}

@c struct REPARSE_DATA_HEADER {
    ReparseTag: u32 = 0,
    ReparseDataLength: u16 = 0,
    Reserved: u16 = 0,
    SubstituteNameOffset: u16 = 0,
    SubstituteNameLength: u16 = 0,
    PrintNameOffset: u16 = 0,
    PrintNameLength: u16 = 0,
}

@c {
    fn GetKernelObjectSecurity(
        handle: HANDLE,
        requested: DWORD,
        descriptor: *!?,
        length: DWORD,
        needed: *DWORD!,
    ): BOOL;
    fn GetSecurityDescriptorOwner(
        descriptor: *!?,
        owner: *PSID!,
        is_defaulted: *BOOL!,
    ): BOOL;
    fn GetSecurityDescriptorDacl(
        descriptor: *!?,
        is_present: *BOOL!,
        dacl: **!?,
        is_defaulted: *BOOL!,
    ): BOOL;
    fn GetAce(acl: *!?, index: DWORD, ace: *(*Ace!)?!): BOOL;
    fn EqualSid(a: PSID, b: PSID): BOOL;
    fn IsWellKnownSid(sid: PSID, kind: i32): BOOL;
    fn IsTokenRestricted(token: HANDLE): BOOL;
    fn ConvertSidToStringSidW(sid: PSID, text: *([*]u16!)?!): BOOL;
    fn ConvertStringSecurityDescriptorToSecurityDescriptorW(
        text: LPCWSTR,
        revision: DWORD,
        descriptor: **!?,
        size: (*DWORD!)?,
    ): BOOL;
    fn GetTokenInformation(
        token: HANDLE,
        info_class: i32,
        info: *!?,
        length: DWORD,
        return_length: *DWORD!,
    ): BOOL;
    fn LocalFree(memory: *!?): *!?;
    fn CloseHandle(hObject: HANDLE): BOOL;
    fn GetCurrentProcess(): HANDLE;
    fn DuplicateHandle(
        hSourceProcessHandle: HANDLE,
        hSourceHandle: HANDLE,
        hTargetProcessHandle: HANDLE,
        lpTargetHandle: *HANDLE!,
        dwDesiredAccess: DWORD,
        bInheritHandle: BOOL,
        dwOptions: DWORD,
    ): BOOL;
    fn SetHandleInformation(hObject: HANDLE, dwMask: DWORD, dwFlags: DWORD): BOOL;
    fn CreateFileW(
        lpFileName: LPCWSTR,
        dwDesiredAccess: DWORD,
        dwShareMode: DWORD,
        lpSecurityAttributes: *!?,
        dwCreationDisposition: DWORD,
        dwFlagsAndAttributes: DWORD,
        hTemplateFile: HANDLE,
    ): HANDLE;
    fn CreateDirectoryW(lpPathName: LPCWSTR, lpSecurityAttributes: *!?): BOOL;
    fn GetFileInformationByHandle(hFile: HANDLE, lpFileInformation: *BY_HANDLE_FILE_INFORMATION!): BOOL;
    fn GetFinalPathNameByHandleW(hFile: HANDLE, lpszFilePath: ([*]u16!)?, cchFilePath: DWORD, dwFlags: DWORD): DWORD;
    fn GetLongPathNameW(lpszShortPath: LPCWSTR, lpszLongPath: ([*]u16!)?, cchBuffer: DWORD): DWORD;
    fn GetEnvironmentVariableW(lpName: LPCWSTR, lpBuffer: ([*]u16!)?, nSize: DWORD): DWORD;
    fn GetModuleHandleW(lpModuleName: LPCWSTR): HANDLE;
    fn GetProcAddress(hModule: HANDLE, lpProcName: LPCSTR): *!?;
    fn GetLastError(): DWORD;
    fn GetCurrentProcessId(): DWORD;
    fn GetTickCount64(): u64;
    fn NtCreateFile(
        FileHandle: *HANDLE!,
        DesiredAccess: u32,
        ObjectAttributes: *nt.OBJECT_ATTRIBUTES!,
        IoStatusBlock: *nt.IO_STATUS_BLOCK!,
        AllocationSize: (*i64!)?,
        FileAttributes: u32,
        ShareAccess: u32,
        CreateDisposition: u32,
        CreateOptions: u32,
        EaBuffer: *!?,
        EaLength: u32,
    ): nt.NTSTATUS;
    fn NtQueryDirectoryFile(
        FileHandle: HANDLE,
        Event: HANDLE,
        ApcRoutine: *!?,
        ApcContext: *!?,
        IoStatusBlock: *nt.IO_STATUS_BLOCK!,
        FileInformation: *!?,
        Length: u32,
        FileInformationClass: u32,
        ReturnSingleEntry: u8,
        FileName: (*nt.UNICODE_STRING!)?,
        RestartScan: u8,
    ): nt.NTSTATUS;
    fn NtSetInformationFile(
        FileHandle: HANDLE,
        IoStatusBlock: *nt.IO_STATUS_BLOCK!,
        FileInformation: *!?,
        Length: u32,
        FileInformationClass: u32,
    ): nt.NTSTATUS;
}

type GetTempPath2WFn = *const fn (DWORD, [*]u16!) callconv(.c) DWORD;

fn pfInvalidHandle(): HANDLE {
    return unsafe { @ptrFromInt(@as(usize, @bitCast(@as(isize, -1)))) };
}

fn pfIsValidHandle(h: HANDLE): bool {
    return h != null && h != pfInvalidHandle();
}

/// The pseudo-handle that `GetCurrentProcessToken()` returns (`-4isize`).
fn pfCurrentProcessToken(): HANDLE {
    return unsafe { @ptrFromInt(@as(usize, @bitCast(@as(isize, -4)))) };
}

/// RAII owner for a Win32 `HANDLE`; closes deterministically in `~init()`.
pub struct OwnedHandle {
    raw: HANDLE = null,

    static fn fromRaw(handle: HANDLE): OwnedHandle? {
        if (!pfIsValidHandle(handle)) return null;
        return OwnedHandle{ raw: handle };
    }

    fn asRaw(): HANDLE { return _.raw; }

    fn intoRaw(*_): HANDLE {
        const h = _.raw;
        _.raw = null;
        return h;
    }

    ~init() {
        if (pfIsValidHandle(_.raw)) {
            * = unsafe { CloseHandle(_.raw) };
        }
        _.raw = null;
    }
}

/// What the system allocated with `LocalAlloc`; freed deterministically via `LocalFree` in `~init()`.
struct LocalMem {
    ptr: *!? = null,

    ~init() {
        if (_.ptr != null) {
            * = unsafe { LocalFree(_.ptr) };
            _.ptr = null;
        }
    }
}

let pf_empty_u8: [0]u8 = undefined;
let pf_empty_u16: [0]u16 = undefined;
let pf_empty_handle: [0]HANDLE = undefined;

/// RAII owned byte buffer with deterministic `~init()` cleanup.
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedBytes { return OwnedBytes{}; }

    static fn fromSlice(src: []const u8): OwnedBytes {
        let b = OwnedBytes.init();
        b.appendSlice(src);
        return move b;
    }

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn slice(): []const u8 {
        if (p := _.ptr) {
            if (_.len_val > 0) return unsafe { p[0.._.len_val] };
        }
        return pf_empty_u8[0..0];
    }

    fn sliceMut(*_): []u8 {
        if (p := _.ptr) {
            if (_.len_val > 0) return unsafe { p[0.._.len_val] };
        }
        return pf_empty_u8[0..0];
    }

    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 64 else _.cap_val * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            const mem = if (_.cap_val == 0)
                std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM")
            else
                std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }

    fn push(*_, byte: u8) {
        _.reserve(1);
        unsafe { _.ptr.?[_.len_val] = byte; }
        _.len_val += 1;
    }

    fn appendSlice(*_, src: []const u8) {
        if (src.len == 0) return;
        _.reserve(src.len);
        unsafe { @memcpy(_.ptr.?[_.len_val .. _.len_val + src.len], src); }
        _.len_val += src.len;
    }

    fn appendU64Decimal(*_, value: u64) {
        let tmp: [24]u8 = undefined;
        let n: usize = 0;
        let v = value;
        if (v == 0) {
            _.push('0');
            return;
        }
        while (v > 0) {
            tmp[n] = @as(u8, @intCast(v % 10)) + '0';
            v /= 10;
            n += 1;
        }
        while (n > 0) {
            n -= 1;
            _.push(tmp[n]);
        }
    }

    fn appendU64Hex(*_, value: u64) {
        const digits: [16]u8 = ['0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'];
        let tmp: [16]u8 = undefined;
        let n: usize = 0;
        let v = value;
        if (v == 0) {
            _.push('0');
            return;
        }
        while (v > 0) {
            tmp[n] = digits[@as(usize, @intCast(v & 0xF))];
            v >>= 4;
            n += 1;
        }
        while (n > 0) {
            n -= 1;
            _.push(tmp[n]);
        }
    }

    fn clone(): OwnedBytes {
        return OwnedBytes.fromSlice(_.slice());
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

/// RAII owned UTF-16 buffer with deterministic `~init()` cleanup.
struct OwnedWide {
    ptr: ([*]u16!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedWide { return OwnedWide{}; }

    static fn allocZeroed(n: usize): OwnedWide {
        let w = OwnedWide.init();
        w.resizeZeroed(n);
        return move w;
    }

    fn len(): usize { return _.len_val; }

    fn slice(): []const u16 {
        if (p := _.ptr) {
            if (_.len_val > 0) return unsafe { p[0.._.len_val] };
        }
        return pf_empty_u16[0..0];
    }

    fn sliceMut(*_): []u16 {
        if (p := _.ptr) {
            if (_.len_val > 0) return unsafe { p[0.._.len_val] };
        }
        return pf_empty_u16[0..0];
    }

    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 64 else _.cap_val * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            const mem = if (_.cap_val == 0)
                std.heap.c_allocator.alloc(u16, new_cap) catch @panic("OOM")
            else
                std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }

    fn resizeZeroed(*_, n: usize) {
        if (n > _.cap_val) {
            _.reserve(n - _.len_val);
        }
        let i: usize = _.len_val;
        while (i < n) : (i += 1) {
            unsafe { _.ptr.?[i] = 0; }
        }
        _.len_val = n;
    }

    fn push(*_, unit: u16) {
        _.reserve(1);
        unsafe { _.ptr.?[_.len_val] = unit; }
        _.len_val += 1;
    }

    fn appendSlice(*_, src: []const u16) {
        if (src.len == 0) return;
        _.reserve(src.len);
        unsafe { @memcpy(_.ptr.?[_.len_val .. _.len_val + src.len], src); }
        _.len_val += src.len;
    }

    fn truncate(*_, new_len: usize) {
        if (new_len < _.len_val) _.len_val = new_len;
    }

    fn asCStr(): ([*:0]const u16!)? {
        if (p := _.ptr) return unsafe { @ptrCast(p) };
        return null;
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

/// RAII 8-byte aligned buffer for Win32 security descriptors and token SIDs.
struct OwnedU64Buf {
    ptr: ([*]u64!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn allocZeroed(count: usize): OwnedU64Buf {
        let b = OwnedU64Buf{};
        b.resizeZeroed(count);
        return move b;
    }

    fn byteLen(): usize { return _.len_val * 8; }

    fn rawPtr(*_): *!? {
        if (p := _.ptr) return unsafe { @ptrCast(p) };
        return null;
    }

    fn firstWord(): u64 {
        if (p := _.ptr) {
            if (_.len_val > 0) return unsafe { p[0] };
        }
        return 0;
    }

    fn resizeZeroed(*_, count: usize) {
        if (count > _.cap_val) {
            let new_cap: usize = if (_.cap_val == 0) count else _.cap_val * 2;
            while (new_cap < count) { new_cap *= 2; }
            unsafe {
                const mem = if (_.cap_val == 0)
                    std.heap.c_allocator.alloc(u64, new_cap) catch @panic("OOM")
                else
                    std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        let i: usize = _.len_val;
        while (i < count) : (i += 1) {
            unsafe { _.ptr.?[i] = 0; }
        }
        _.len_val = count;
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

/// RAII list of raw `HANDLE`s (returned by `handlesForChildren`).
pub struct HandleList {
    ptr: ([*]HANDLE!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): HandleList { return HandleList{}; }

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn slice(): []const HANDLE {
        if (p := _.ptr) {
            if (_.len_val > 0) return unsafe { p[0.._.len_val] };
        }
        return pf_empty_handle[0..0];
    }

    fn push(*_, handle: HANDLE) {
        if (_.len_val + 1 > _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.cap_val == 0)
                    std.heap.c_allocator.alloc(HANDLE, new_cap) catch @panic("OOM")
                else
                    std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = handle; }
        _.len_val += 1;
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

/// RAII list of `OwnedBytes` paths (used for iterative traversal and verified cache).
struct BytesList {
    ptr: ([*]OwnedBytes!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): BytesList { return BytesList{}; }

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn at(idx: usize): []const u8 {
        return unsafe { _.ptr.?[idx].slice() };
    }

    fn push(*_, move item: OwnedBytes) {
        if (_.len_val + 1 > _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.cap_val == 0)
                    std.heap.c_allocator.alloc(OwnedBytes, new_cap) catch @panic("OOM")
                else
                    std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = move item; }
        _.len_val += 1;
    }

    fn pop(*_): OwnedBytes? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { move _.ptr.?[_.len_val] };
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

/// What the token says of one SID: a pointer, and behind it the SID itself.
struct TokenSid {
    buf: OwnedU64Buf,

    static fn query(token: HANDLE, info_class: i32): TokenSid? {
        let sid = OwnedU64Buf.allocZeroed(16);
        let length: DWORD = 0;
        // SAFETY: `token` is open; the buffer is writable for the length given.
        const is_read = unsafe {
            GetTokenInformation(
                token,
                info_class,
                sid.rawPtr(),
                @intCast(sid.byteLen()),
                &length,
            )
        };
        // The pointer is null where the token has no such SID.
        if (is_read != 0 && sid.firstWord() != 0) {
            return TokenSid{ buf: move sid };
        }
        return null;
    }

    fn asPtr(): PSID {
        const addr: usize = @intCast(_.buf.firstWord());
        return unsafe { @ptrFromInt(addr) };
    }

    fn toText(): OwnedBytes? {
        let text_ptr: ([*]u16!)? = null;
        // SAFETY: a valid SID and a valid out-param.
        if (unsafe { ConvertSidToStringSidW(_.asPtr(), &text_ptr) } == 0) {
            return null;
        }
        if (raw := text_ptr) {
            const guard = LocalMem{ ptr: unsafe { @ptrCast(raw) } };
            * = guard;
            let len: usize = 0;
            while (unsafe { raw[len] } != 0) : (len += 1) {}
            const units = unsafe { raw[0..len] };
            const decoded = wtf16.decodeUntilNul(units);
            return OwnedBytes.fromSlice(decoded.slice());
        }
        return null;
    }
}

fn pfIsSep(b: u8): bool {
    return b == '\\' || b == '/';
}

fn pfToLowerAscii(b: u8): u8 {
    return if (b >= 'A' && b <= 'Z') b + 32 else b;
}

fn pfEqlIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (pfToLowerAscii(a[i]) != pfToLowerAscii(b[i])) return false;
    }
    return true;
}

fn pfIsAsciiAlpha(b: u8): bool {
    return (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z');
}

/// Checks whether `path` is a fully qualified Windows path (drive-letter `X:\` or UNC `\\server\share`).
fn pfIsFullyQualified(path: []const u8): bool {
    if (path.len >= 3 && pfIsAsciiAlpha(path[0]) && path[1] == ':' && pfIsSep(path[2])) {
        return true;
    }
    if (path.len >= 2 && pfIsSep(path[0]) && pfIsSep(path[1])) {
        return true;
    }
    return false;
}

fn pfWithoutTrailingSep(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 3 && pfIsSep(path[end - 1])) {
        end -= 1;
    }
    return path[0..end];
}

fn pfRootLen(path: []const u8): usize {
    if (path.len >= 3 && pfIsAsciiAlpha(path[0]) && path[1] == ':' && pfIsSep(path[2])) {
        return 3;
    }
    if (path.len >= 2 && pfIsSep(path[0]) && pfIsSep(path[1])) {
        // UNC `\\server\share`
        let i: usize = 2;
        while (i < path.len && !pfIsSep(path[i])) : (i += 1) {}
        if (i < path.len) i += 1;
        while (i < path.len && !pfIsSep(path[i])) : (i += 1) {}
        if (i < path.len && pfIsSep(path[i])) i += 1;
        return i;
    }
    return 0;
}

fn pfDirname(path: []const u8): ([]const u8)? {
    const root_len = pfRootLen(path);
    const trimmed = pfWithoutTrailingSep(path);
    if (trimmed.len <= root_len) return null;
    let i = trimmed.len;
    while (i > root_len) {
        i -= 1;
        if (pfIsSep(trimmed[i])) {
            if (i < root_len) return trimmed[0..root_len];
            return trimmed[0..i];
        }
    }
    if (root_len > 0) return trimmed[0..root_len];
    return null;
}

fn pfJoin(parent: []const u8, name: []const u8): OwnedBytes {
    let out = OwnedBytes.fromSlice(parent);
    if (out.len() > 0 && !pfIsSep(out.slice()[out.len() - 1])) {
        out.push('\\');
    }
    out.appendSlice(name);
    return move out;
}

fn pfEncodeUtf16Nul(bytes: []const u8): OwnedWide {
    let wide = OwnedWide.allocZeroed(bytes.len + 2);
    const res = wtf16.encode(bytes, wide.sliceMut());
    wide.truncate(res.len);
    wide.push(0);
    return move wide;
}

fn pfDecodeUtf16(units: []const u16): OwnedBytes {
    const needed = wtf16.decodedLen(units);
    if (needed == 0) return OwnedBytes.init();
    let out = OwnedBytes.init();
    out.reserve(needed);
    let i: usize = 0;
    while (i < needed) : (i += 1) {
        out.push(0);
    }
    const written_opt = wtf16.decode(units, out.sliceMut());
    if (w := written_opt) {
        out.len_val = w;
    } else {
        out.len_val = 0;
    }
    return move out;
}

fn pfLongPathWide(path: []const u8): OwnedWide {
    let wide = OwnedWide.init();
    const has_prefix = path.len >= 4 && path[0] == '\\' && path[1] == '\\' && (path[2] == '?' || path[2] == '.') && path[3] == '\\';
    if (!has_prefix && path.len >= 248 && pfIsFullyQualified(path)) {
        if (path.len >= 2 && pfIsSep(path[0]) && pfIsSep(path[1])) {
            const unc_pfx: [8]u16 = ['\\', '\\', '?', '\\', 'U', 'N', 'C', '\\'];
            wide.appendSlice(unc_pfx[0..8]);
            const tail = pfEncodeUtf16Nul(path[2..path.len]);
            wide.appendSlice(tail.slice());
            return move wide;
        } else {
            const pfx: [4]u16 = ['\\', '\\', '?', '\\'];
            wide.appendSlice(pfx[0..4]);
            const tail = pfEncodeUtf16Nul(path);
            wide.appendSlice(tail.slice());
            return move wide;
        }
    }
    return pfEncodeUtf16Nul(path);
}

fn pfToNtPath(path: []const u8): nt.NtPath? {
    let wide = pfEncodeUtf16Nul(path);
    const len_no_nul = if (wide.len() > 0) wide.len() - 1 else 0;
    let nt_path = nt.NtPath.init(wide.sliceMut(), len_no_nul);
    if (!nt_path.isOk()) return null;
    return move nt_path;
}

fn pfNtCreateFile(
    nt_path: *const nt.NtPath,
    access_mask: u32,
    disposition: u32,
    options: u32,
    attributes: u32,
    sharing_mode: u32,
    security_descriptor: *!?,
): OwnedHandle? {
    const rn = nt_path.rootAndName();
    let ustr = nt.toUnicodeString(rn.name) ?? return null;
    let oa = nt.OBJECT_ATTRIBUTES{
        Length: @sizeOf(nt.OBJECT_ATTRIBUTES),
        RootDirectory: rn.root,
        ObjectName: unsafe { &ustr },
        Attributes: nt.OBJ_CASE_INSENSITIVE,
        SecurityDescriptor: security_descriptor,
        SecurityQualityOfService: null,
    };
    let iosb = nt.IO_STATUS_BLOCK{};
    let handle: HANDLE = null;
    const status = unsafe {
        NtCreateFile(
            &handle,
            access_mask,
            &oa,
            &iosb,
            null,
            attributes,
            sharing_mode,
            disposition,
            options,
            null,
            0,
        )
    };
    if (!nt.ntSuccess(status)) return null;
    return OwnedHandle.fromRaw(handle);
}

fn pfDeleteByHandle(handle: HANDLE): bool {
    let disp = FILE_DISPOSITION_INFORMATION{ DeleteFile: 1 };
    let iosb = nt.IO_STATUS_BLOCK{};
    const status = unsafe {
        NtSetInformationFile(
            handle,
            &iosb,
            @ptrCast(&disp),
            @sizeOf(FILE_DISPOSITION_INFORMATION),
            @intFromEnum(nt.FileInformationClass.Disposition),
        )
    };
    return nt.ntSuccess(status);
}

fn pfReopenAndDelete(move handle: OwnedHandle): bool {
    let empty_name = nt.UNICODE_STRING{};
    let oa = nt.OBJECT_ATTRIBUTES{
        Length: @sizeOf(nt.OBJECT_ATTRIBUTES),
        RootDirectory: handle.asRaw(),
        ObjectName: unsafe { &empty_name },
        Attributes: 0,
        SecurityDescriptor: null,
        SecurityQualityOfService: null,
    };
    let iosb = nt.IO_STATUS_BLOCK{};
    let del_handle: HANDLE = null;
    const status = unsafe {
        NtCreateFile(
            &del_handle,
            DELETE_ACCESS | SYNCHRONIZE,
            &oa,
            &iosb,
            null,
            0,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_OPEN_REPARSE_POINT | FILE_SYNCHRONOUS_IO_NONALERT,
            null,
            0,
        )
    };
    if (!nt.ntSuccess(status)) return false;
    const owned_del = OwnedHandle.fromRaw(del_handle) ?? return false;
    return pfDeleteByHandle(owned_del.asRaw());
}

fn pfCanBeDeleted(handle: HANDLE): bool {
    if (!pfDeleteByHandle(handle)) return false;
    let disp = FILE_DISPOSITION_INFORMATION{ DeleteFile: 0 };
    let iosb = nt.IO_STATUS_BLOCK{};
    * = unsafe {
        NtSetInformationFile(
            handle,
            &iosb,
            @ptrCast(&disp),
            @sizeOf(FILE_DISPOSITION_INFORMATION),
            @intFromEnum(nt.FileInformationClass.Disposition),
        )
    };
    return true;
}

/// Whether it's a folder and not a link to one.
fn isPlainFolder(handle: HANDLE): bool {
    const kind = FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT;
    let info = BY_HANDLE_FILE_INFORMATION{};
    if (unsafe { GetFileInformationByHandle(handle, &info) } == 0) {
        return false;
    }
    return (info.dwFileAttributes & kind) == FILE_ATTRIBUTE_DIRECTORY;
}

/// A volume can be mounted at a folder, and then it needs no letter.
fn isRootOfVolume(handle: HANDLE): bool {
    let buf = OwnedWide.allocZeroed(W_PATH_BUF_CAP);
    const len: usize = @intCast(unsafe {
        GetFinalPathNameByHandleW(handle, buf.ptr, @intCast(buf.len()), VOLUME_NAME_NONE)
    });
    if (len == 1) {
        return buf.slice()[0] == '\\';
    }
    return false;
}

/// Without links. An AppContainer isn't told it for other drives than that of Windows.
fn queryPath(handle: HANDLE): OwnedBytes? {
    let buf = OwnedWide.allocZeroed(W_PATH_BUF_CAP);
    const len: usize = @intCast(unsafe {
        GetFinalPathNameByHandleW(handle, buf.ptr, @intCast(buf.len()), VOLUME_NAME_DOS)
    });
    if (len == 0 || len >= buf.len()) return null;
    let units = buf.slice()[0..len];
    if (units.len >= 4 && units[0] == '\\' && units[1] == '\\' && units[2] == '?' && units[3] == '\\') {
        units = units[4..units.len];
    }
    return pfDecodeUtf16(units);
}

/// `C:\Program Files` for `C:\PROGRA~1`.
fn expandShortNames(path: []const u8): OwnedBytes? {
    const src = pfLongPathWide(path);
    let buf = OwnedWide.allocZeroed(W_PATH_BUF_CAP);
    const len: usize = @intCast(unsafe {
        GetLongPathNameW(src.asCStr(), buf.ptr, @intCast(buf.len()))
    });
    if (len == 0 || len >= buf.len()) return null;
    let units = buf.slice()[0..len];
    if (units.len >= 4 && units[0] == '\\' && units[1] == '\\' && units[2] == '?' && units[3] == '\\') {
        units = units[4..units.len];
    }
    return pfDecodeUtf16(units);
}

fn pfReadlink(path: []const u8): OwnedBytes? {
    const handle = Folder.openEntry(path) ?? return null;
    let raw_buf: [16384]u8 = undefined;
    const data = nt.getReparsePoint(handle.asRaw(), raw_buf[0..16384]) ?? return null;
    if (data.len < @sizeOf(REPARSE_DATA_HEADER)) return null;
    const hdr: *const REPARSE_DATA_HEADER! = unsafe { @ptrCast(@alignCast(data.ptr)) };
    const tag = unsafe { hdr.ReparseTag };
    // IO_REPARSE_TAG_SYMLINK (0xA000000C) has an extra 4-byte Flags field; IO_REPARSE_TAG_MOUNT_POINT (0xA0000003) does not.
    const path_buf_offset: usize = if (tag == 0xA000_000C) 20 else if (tag == 0xA000_0003) 16 else return null;
    const sub_off: usize = @as(usize, unsafe { hdr.SubstituteNameOffset });
    const sub_len: usize = @as(usize, unsafe { hdr.SubstituteNameLength });
    const start = path_buf_offset + sub_off;
    if (start + sub_len > data.len || (sub_len % 2) != 0) return null;
    const unit_count = sub_len / 2;
    let wide = OwnedWide.allocZeroed(unit_count);
    let i: usize = 0;
    while (i < unit_count) : (i += 1) {
        const lo = @as(u16, data[start + i * 2]);
        const hi = @as(u16, data[start + i * 2 + 1]);
        wide.sliceMut()[i] = lo | (hi << 8);
    }
    let units = wide.slice();
    if (units.len >= 4 && units[0] == '\\' && units[1] == '?' && units[2] == '?' && units[3] == '\\') {
        units = units[4..units.len];
    }
    return pfDecodeUtf16(units);
}

fn pfMkdir(path: []const u8): bool {
    const wide = pfLongPathWide(path);
    if (unsafe { CreateDirectoryW(wide.asCStr(), null) } != 0) return true;
    return unsafe { GetLastError() } == ERROR_ALREADY_EXISTS;
}

fn pfMkdirRecursive(path: []const u8): bool {
    if (pfMkdir(path)) return true;
    if (parent := pfDirname(path)) {
        if (pfMkdirRecursive(parent)) {
            return pfMkdir(path);
        }
    }
    return false;
}

/// Enumerates direct child names (excluding `.` and `..`) of an open directory handle.
fn pfListDirNames(dir_handle: HANDLE): BytesList? {
    let names = BytesList.init();
    let buf: [8192]u8 = undefined;
    let restart: u8 = 1;
    while (true) {
        let iosb = nt.IO_STATUS_BLOCK{};
        const status = unsafe {
            NtQueryDirectoryFile(
                dir_handle,
                null,
                null,
                null,
                &iosb,
                @ptrCast(&buf[0]),
                8192,
                @intFromEnum(nt.FileInformationClass.Directory),
                0,
                null,
                restart,
            )
        };
        restart = 0;
        if (status == nt.STATUS_NO_MORE_FILES || status == nt.STATUS_NO_SUCH_FILE) {
            break;
        }
        if (!nt.ntSuccess(status)) {
            return null;
        }
        let offset: usize = 0;
        while (offset + @sizeOf(FILE_DIRECTORY_INFORMATION) <= 8192) {
            const entry: *const FILE_DIRECTORY_INFORMATION! = unsafe { @ptrCast(@alignCast(&buf[offset])) };
            const name_bytes: usize = @as(usize, unsafe { entry.FileNameLength });
            const name_off = offset + @sizeOf(FILE_DIRECTORY_INFORMATION);
            if (name_off + name_bytes <= 8192 && (name_bytes % 2) == 0) {
                const unit_count = name_bytes / 2;
                let wide = OwnedWide.allocZeroed(unit_count);
                let i: usize = 0;
                while (i < unit_count) : (i += 1) {
                    const lo = @as(u16, buf[name_off + i * 2]);
                    const hi = @as(u16, buf[name_off + i * 2 + 1]);
                    wide.sliceMut()[i] = lo | (hi << 8);
                }
                const utf8 = pfDecodeUtf16(wide.slice());
                const s = utf8.slice();
                const is_dot = (s.len == 1 && s[0] == '.') || (s.len == 2 && s[0] == '.' && s[1] == '.');
                if (!is_dot) {
                    names.push(move utf8);
                }
            }
            const next_off: usize = @as(usize, unsafe { entry.NextEntryOffset });
            if (next_off == 0) break;
            offset += next_off;
        }
    }
    return move names;
}

/// Whether nothing below the folder at `path` is open, and no program from there runs.
fn isContentUnused(path: []const u8): bool {
    let folders = BytesList.init();
    folders.push(OwnedBytes.fromSlice(path));
    while (folder := folders.pop()) {
        const dir_handle = Folder.openFor(FILE_LIST_DIRECTORY | SYNCHRONIZE, SHARE_ALL_BUT_DELETION, folder.slice()) ?? return false;
        const names = pfListDirNames(dir_handle.asRaw()) ?? return false;
        let i: usize = 0;
        while (i < names.len()) : (i += 1) {
            const child_path = pfJoin(folder.slice(), names.at(i));
            const nt_path = pfToNtPath(child_path.slice()) ?? return false;
            // `sharing_mode: 0` fails if it is open already.
            const handle = pfNtCreateFile(
                &nt_path,
                DELETE_ACCESS | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
                FILE_OPEN,
                FILE_OPEN_REPARSE_POINT | FILE_SYNCHRONOUS_IO_NONALERT,
                0,
                0,
                null,
            ) ?? return false;
            if (isPlainFolder(handle.asRaw())) {
                folders.push(move child_path);
            } else if (!pfCanBeDeleted(handle.asRaw())) {
                return false;
            }
        }
    }
    return true;
}

fn pfDeleteTree(path: []const u8): bool {
    const nt_path = pfToNtPath(path) ?? return false;
    const handle = pfNtCreateFile(
        &nt_path,
        FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES | DELETE_ACCESS | SYNCHRONIZE,
        FILE_OPEN,
        FILE_OPEN_REPARSE_POINT | FILE_SYNCHRONOUS_IO_NONALERT,
        0,
        SHARE_ALL_BUT_DELETION | FILE_SHARE_DELETE,
        null,
    ) ?? return false;
    if (isPlainFolder(handle.asRaw())) {
        const names = pfListDirNames(handle.asRaw()) ?? return false;
        let i: usize = 0;
        while (i < names.len()) : (i += 1) {
            const child = pfJoin(path, names.at(i));
            if (!pfDeleteTree(child.slice())) return false;
        }
    }
    return pfDeleteByHandle(handle.asRaw());
}

struct Folder {
    handle: OwnedHandle,
    path: OwnedBytes,

    static fn fromHandle(move handle: OwnedHandle): Folder? {
        if (!isPlainFolder(handle.asRaw())) return null;
        const path = queryPath(handle.asRaw()) ?? return null;
        return Folder{ handle: move handle, path: move path };
    }

    static fn openFor(access: DWORD, sharing: DWORD, path: []const u8): OwnedHandle? {
        const wide = pfLongPathWide(path);
        const raw = unsafe {
            CreateFileW(
                wide.asCStr(),
                access,
                sharing,
                null,
                OPEN_EXISTING,
                FILE_FLAG_BACKUP_SEMANTICS,
                null,
            )
        };
        return OwnedHandle.fromRaw(raw);
    }

    /// What lies at `path`, which can be a link or a folder that a volume is mounted at.
    static fn openEntry(path: []const u8): OwnedHandle? {
        const wide = pfLongPathWide(path);
        const raw = unsafe {
            CreateFileW(
                wide.asCStr(),
                READ_CONTROL,
                SHARE_ALL_BUT_DELETION | FILE_SHARE_DELETE,
                null,
                OPEN_EXISTING,
                FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
                null,
            )
        };
        return OwnedHandle.fromRaw(raw);
    }

    /// The folder that `path` leads to, if this user can make files and folders in it.
    static fn open(path: []const u8): Folder? {
        const access = READ_CONTROL | FILE_ADD_FILE | FILE_ADD_SUBDIRECTORY;
        const handle = Folder.openFor(access, SHARE_ALL_BUT_DELETION, path) ?? return null;
        return Folder.fromHandle(move handle);
    }

    /// The folder that `path` leads to, if this user can make folders in it. More isn't needed for one of its own in there.
    static fn openForFolders(path: []const u8): Folder? {
        const handle = Folder.openFor(FILE_ADD_SUBDIRECTORY, SHARE_ALL_BUT_DELETION, path) ?? return null;
        return Folder.fromHandle(move handle);
    }

    /// Whether `path` names this folder without a link. Case makes no difference, nor do short names.
    fn isNamedBy(path: []const u8): bool {
        if (pfEqlIgnoreAsciiCase(_.path.slice(), path)) return true;
        if (long := expandShortNames(path)) {
            return pfEqlIgnoreAsciiCase(_.path.slice(), long.slice());
        }
        return false;
    }

    /// The path, without links, of the folder that `path` leads to.
    static fn find(path: []const u8): OwnedBytes? {
        const sharing = SHARE_ALL_BUT_DELETION | FILE_SHARE_DELETE;
        const handle = Folder.openFor(FILE_READ_ATTRIBUTES, sharing, path) ?? return null;
        let folder = Folder.fromHandle(move handle) ?? return null;
        return move folder.path;
    }

    static fn makeAndOpen(path: []const u8): Folder? {
        if (existing := Folder.open(path)) return move existing;
        if (!pfMkdirRecursive(path)) return null;
        return Folder.open(path);
    }

    /// Leaves it open until the process ends. Nobody can rename or remove it until then, nor rename a folder that it is in.
    fn hold(*_): OwnedBytes {
        * = _.handle.intoRaw();
        return _.path.clone();
    }

    /// The same until the programs have ended too that this process starts, and those that they start. They can outlive it.
    fn holdWithChildren(*_): OwnedBytes {
        const raw = _.handle.intoRaw();
        * = unsafe { SetHandleInformation(raw, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT) };
        pfPushHeldWithChildren(raw);
        return _.path.clone();
    }
}

struct User {
    sid: TokenSid,
    /// The AppContainer that the process runs in. It can only open what lets in both: the user and the container.
    container: TokenSid? = null,

    static fn current(): User? {
        const token = pfCurrentProcessToken();
        const sid = TokenSid.query(token, TOKEN_USER) ?? return null;
        const container = TokenSid.query(token, TOKEN_APP_CONTAINER_SID);
        return User{ sid: move sid, container: move container };
    }

    fn trusts(sid: PSID): bool {
        const well_known: [4]i32 = [
            CREATOR_OWNER,
            CREATOR_OWNER_RIGHTS,
            LOCAL_SYSTEM,
            BUILTIN_ADMINISTRATORS,
        ];
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (unsafe { IsWellKnownSid(sid, well_known[i]) } != 0) return true;
        }
        if (unsafe { EqualSid(sid, _.sid.asPtr()) } != 0) return true;
        const ti_ptr: PSID = unsafe { @ptrCast(@constCast(&TRUSTED_INSTALLER)) };
        return unsafe { EqualSid(sid, ti_ptr) } != 0;
    }

    fn mayHaveAccess(sid: PSID): bool {
        if (c := _.container) {
            if (unsafe { EqualSid(sid, c.asPtr()) } != 0) return true;
        }
        return _.trusts(sid);
    }

    /// Whether the file belongs to somebody trusted, and nobody else has one of `rights` to it.
    fn aloneHas(rights: Rights, handle: HANDLE): bool {
        let needed: DWORD = 0;
        let buffer = OwnedU64Buf.allocZeroed(128);
        let is_read = unsafe {
            GetKernelObjectSecurity(
                handle,
                OWNER_AND_DACL,
                buffer.rawPtr(),
                @intCast(buffer.byteLen()),
                &needed,
            )
        } != 0;
        if (!is_read) {
            const words: usize = (@as(usize, needed) + 7) / 8;
            if (words == 0) return false;
            buffer.resizeZeroed(words);
            is_read = unsafe {
                GetKernelObjectSecurity(
                    handle,
                    OWNER_AND_DACL,
                    buffer.rawPtr(),
                    needed,
                    &needed,
                )
            } != 0;
        }
        if (!is_read) return false;
        const descriptor = buffer.rawPtr();
        let owner: PSID = null;
        let dacl: *!? = null;
        let is_present: BOOL = 0;
        let is_defaulted: BOOL = 0;
        const ok = unsafe {
            GetSecurityDescriptorOwner(descriptor, &owner, &is_defaulted) != 0
                && GetSecurityDescriptorDacl(descriptor, &is_present, &dacl, &is_defaulted) != 0
        };
        if (!ok || owner == null || is_present == 0 || dacl == null) {
            return false;
        }
        if (!_.trusts(owner)) {
            return false;
        }
        const acl_hdr: *const Acl! = unsafe { @ptrCast(@alignCast(dacl.?)) };
        const count: u32 = @as(u32, unsafe { acl_hdr.count });
        let index: u32 = 0;
        while (index < count) : (index += 1) {
            let ace_opt: (*Ace!)? = null;
            if (unsafe { GetAce(dacl, index, &ace_opt) } == 0) return false;
            const ace = ace_opt ?? return false;
            const kind = unsafe { ace.kind };
            const flags = unsafe { ace.flags };
            let is_denied = false;
            let k: usize = 0;
            while (k < 4) : (k += 1) {
                if (ACCESS_DENIED_ACES[k] == kind) {
                    is_denied = true;
                    break;
                }
            }
            if (is_denied || ((flags & INHERIT_ONLY_ACE) != 0 && !rights.counts_inherit_only)) {
                continue;
            }
            if (kind != ACCESS_ALLOWED_ACE && kind != ACCESS_ALLOWED_CALLBACK_ACE) {
                return false;
            }
            const mask = unsafe { ace.mask };
            if ((mask & rights.mask) != 0) {
                const sid_ptr: PSID = unsafe { @ptrCast(&ace.sid) };
                if (!_.mayHaveAccess(sid_ptr)) return false;
            }
        }
        return true;
    }

    /// Opens the folder at `path`, which nobody else can access. `disposition` is `FILE_CREATE` or `FILE_OPEN_IF`.
    fn makePrivate(path: []const u8, disposition: u32): Folder? {
        const nt_path = pfToNtPath(path) ?? return null;
        const user_sid = _.sid.toText() ?? return null;
        let sddl = OwnedBytes.init();
        sddl.appendSlice("O:");
        sddl.appendSlice(user_sid.slice());
        sddl.appendSlice("D:P(A;OICI;FA;;;");
        sddl.appendSlice(user_sid.slice());
        sddl.appendSlice(")(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)");
        if (c := _.container) {
            const c_text = c.toText() ?? return null;
            sddl.appendSlice("(A;OICI;FA;;;");
            sddl.appendSlice(c_text.slice());
            sddl.appendSlice(")");
        }
        const sddl_wide = pfEncodeUtf16Nul(sddl.slice());
        let descriptor: *!? = null;
        if (unsafe {
            ConvertStringSecurityDescriptorToSecurityDescriptorW(
                sddl_wide.asCStr(),
                SDDL_REVISION_1,
                &descriptor,
                null,
            )
        } == 0) {
            return null;
        }
        const desc_guard = LocalMem{ ptr: descriptor };
        * = desc_guard;
        let handle = pfNtCreateFile(
            &nt_path,
            FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES | READ_CONTROL | SYNCHRONIZE,
            disposition,
            FILE_DIRECTORY_FILE | FILE_OPEN_REPARSE_POINT | FILE_SYNCHRONOUS_IO_NONALERT,
            FILE_ATTRIBUTE_NORMAL,
            SHARE_ALL_BUT_DELETION,
            descriptor,
        ) ?? return null;
        const is_private = isPlainFolder(handle.asRaw()) && _.aloneHas(ANY_RIGHT, handle.asRaw());
        const is_always_new = disposition == FILE_CREATE;
        if (is_private) {
            if (resolved := queryPath(handle.asRaw())) {
                return Folder{ handle: move handle, path: move resolved };
            } else if (!is_always_new) {
                return Folder{ handle: move handle, path: OwnedBytes.fromSlice(path) };
            } else {
                * = pfReopenAndDelete(move handle);
                return null;
            }
        } else {
            if (is_always_new) {
                * = pfReopenAndDelete(move handle);
            }
            return null;
        }
    }

    /// Removes the folder at `path` if only this user can access it, and neither it nor anything in it is open.
    fn removeUnused(path: []const u8): bool {
        const nt_path = pfToNtPath(path) ?? return false;
        const handle = pfNtCreateFile(
            &nt_path,
            FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES | READ_CONTROL | DELETE_ACCESS | SYNCHRONIZE,
            FILE_OPEN,
            FILE_DIRECTORY_FILE | FILE_OPEN_REPARSE_POINT | FILE_SYNCHRONOUS_IO_NONALERT,
            0,
            SHARE_ALL_BUT_DELETION,
            null,
        ) ?? return false;
        if (!isPlainFolder(handle.asRaw()) || !_.aloneHas(ANY_RIGHT, handle.asRaw())) {
            return false;
        }
        if (!isContentUnused(path)) {
            return false;
        }
        const names = pfListDirNames(handle.asRaw()) ?? return false;
        let i: usize = 0;
        while (i < names.len()) : (i += 1) {
            const child = pfJoin(path, names.at(i));
            if (!pfDeleteTree(child.slice())) return false;
        }
        return pfDeleteByHandle(handle.asRaw());
    }

    /// Makes a new folder in `shared`, which others can write to as well.
    fn makeNewIn(shared: *const Folder): Folder? {
        const numbered: usize = 256;
        let prefix = OwnedBytes.fromSlice(".bun-");
        prefix.appendU64Decimal(@as(u64, unsafe { GetCurrentProcessId() }));
        prefix.appendSlice("-temp-");
        let number: usize = 0;
        while (number < numbered) : (number += 1) {
            let name = prefix.clone();
            name.appendU64Decimal(@as(u64, number));
            const full = pfJoin(shared.path.slice(), name.slice());
            if (folder := _.makePrivate(full.slice(), FILE_CREATE)) {
                return move folder;
            }
            if (_.removeUnused(full.slice())) {
                if (folder := _.makePrivate(full.slice(), FILE_CREATE)) {
                    return move folder;
                }
            }
        }
        let rand_name = prefix.clone();
        const seed: u64 = unsafe { GetTickCount64() } ^ (@as(u64, unsafe { GetCurrentProcessId() }) << 32);
        rand_name.appendU64Hex(seed);
        const full = pfJoin(shared.path.slice(), rand_name.slice());
        return _.makePrivate(full.slice(), FILE_CREATE);
    }

    fn aloneCanChange(folder: *const Folder): bool {
        return _.aloneHas(RIGHTS_TO_CHANGE, folder.handle.asRaw());
    }

    /// If `path` is a folder that a volume is mounted at, whether only trusted accounts can change that folder.
    fn aloneCanUnmount(path: []const u8, handle: HANDLE): bool {
        if (pfDirname(path) == null || !isRootOfVolume(handle)) {
            return true;
        }
        const mount = Folder.openEntry(path) ?? return false;
        return _.aloneHas(RIGHTS_TO_CHANGE, mount.asRaw());
    }

    /// Whether only trusted accounts can rename or remove the folders that `folder` is in.
    fn aloneCanReplaceParentsOf(folder: *const Folder): bool {
        if (!_.aloneCanUnmount(folder.path.slice(), folder.handle.asRaw())) {
            return false;
        }
        let parent = pfDirname(folder.path.slice());
        while (path := parent) {
            parent = pfDirname(path);
            const sharing = SHARE_ALL_BUT_DELETION | FILE_SHARE_DELETE;
            const handle = Folder.openFor(READ_CONTROL, sharing, path) ?? return false;
            const rights = if (parent == null || isRootOfVolume(handle.asRaw()))
                RIGHTS_TO_REPLACE_ENTRIES
            else
                RIGHTS_TO_REPLACE;
            if (!_.aloneHas(rights, handle.asRaw()) || !_.aloneCanUnmount(path, handle.asRaw())) {
                return false;
            }
        }
        return true;
    }

    /// Whether only trusted accounts can change where `path` leads.
    fn aloneCanRedirect(path: []const u8, links_left: u32): bool {
        let ancestors = BytesList.init();
        let cur: ([]const u8)? = pfWithoutTrailingSep(path);
        while (p := cur) {
            ancestors.push(OwnedBytes.fromSlice(p));
            cur = pfDirname(p);
        }
        // From the root on, so that there is no link in front of the first one that is found.
        let idx = ancestors.len();
        while (idx > 0) {
            idx -= 1;
            const entry = ancestors.at(idx);
            const handle = Folder.openEntry(entry) ?? return false;
            if (isPlainFolder(handle.asRaw())) {
                const rights = if (pfDirname(entry) == null) RIGHTS_TO_REPLACE_ENTRIES else RIGHTS_TO_REPLACE;
                if (!_.aloneHas(rights, handle.asRaw())) return false;
                continue;
            }
            if (!_.aloneHas(RIGHTS_TO_CHANGE, handle.asRaw())) {
                return false;
            }
            const sharing = SHARE_ALL_BUT_DELETION | FILE_SHARE_DELETE;
            if (target := Folder.openFor(READ_CONTROL, sharing, entry)) {
                if (isRootOfVolume(target.asRaw())) {
                    if (!_.aloneHas(RIGHTS_TO_REPLACE_ENTRIES, target.asRaw())) return false;
                    continue;
                }
            }
            const link_target = pfReadlink(entry) ?? return false;
            if (links_left == 0) return false;
            let resolved = if (pfIsFullyQualified(link_target.slice()))
                link_target.clone()
            else
                pfJoin(pfDirname(entry) ?? entry, link_target.slice());
            if (path.len > entry.len) {
                let rest = path[entry.len..path.len];
                if (rest.len > 0 && pfIsSep(rest[0])) rest = rest[1..rest.len];
                if (rest.len > 0) {
                    resolved = pfJoin(resolved.slice(), rest);
                }
            }
            return _.aloneCanRedirect(resolved.slice(), links_left - 1);
        }
        return true;
    }
}

/// Process-wide held folder handles inherited by children.
let pf_held_mutex: std.Thread.Mutex = .{};
let pf_held_handles: HandleList = HandleList.init();

fn pfPushHeldWithChildren(handle: HANDLE) {
    pf_held_mutex.lock();
    defer pf_held_mutex.unlock();
    pf_held_handles.push(handle);
}

/// For the list of handles that a child inherits.
pub fn handlesForChildren(): HandleList {
    pf_held_mutex.lock();
    defer pf_held_mutex.unlock();
    let out = HandleList.init();
    const src = pf_held_handles.slice();
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        out.push(src[i]);
    }
    return move out;
}

/// For a child that inherits nothing.
pub fn duplicateHandlesForChild(child: HANDLE) {
    const handles = handlesForChildren();
    const src = handles.slice();
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        let target: HANDLE = null;
        * = unsafe {
            DuplicateHandle(
                GetCurrentProcess(),
                src[i],
                child,
                &target,
                0,
                1,
                DUPLICATE_SAME_ACCESS,
            )
        };
    }
}

let pf_verified_mutex: std.Thread.Mutex = .{};
let pf_verified_folders: BytesList = BytesList.init();

/// Makes the folder at `path`, or finds it. Returns whether nobody else can access it.
pub fn makeOrFind(path: []const u8, must_be_new: bool): bool {
    pf_verified_mutex.lock();
    defer pf_verified_mutex.unlock();
    let i: usize = 0;
    while (i < pf_verified_folders.len()) : (i += 1) {
        if (std.mem.eql(u8, pf_verified_folders.at(i), path)) {
            return true;
        }
    }
    const disposition: u32 = if (must_be_new) FILE_CREATE else FILE_OPEN_IF;
    const u = User.current() ?? return false;
    let folder = u.makePrivate(path, disposition) ?? return false;
    * = folder.hold();
    pf_verified_folders.push(OwnedBytes.fromSlice(path));
    return true;
}

/// Whether no other user can make something in the folder that `file` is in, unless they can replace `file` too.
pub fn isFolderAsClosedAs(file: []const u8): bool {
    const u = User.current() ?? return false;
    const sharing = SHARE_ALL_BUT_DELETION | FILE_SHARE_DELETE;
    if (parent := pfDirname(file)) {
        if (handle := Folder.openFor(READ_CONTROL, sharing, parent)) {
            if (u.aloneHas(RIGHTS_TO_CHANGE, handle.asRaw())) return true;
        }
    }
    if (handle := Folder.openFor(READ_CONTROL, sharing, file)) {
        return !u.aloneHas(RIGHTS_TO_CHANGE, handle.asRaw());
    }
    return true;
}

struct OwnFolder {
    path: OwnedBytes,
    /// Whether later processes of this user find the same one.
    is_lasting: bool,
}

/// What became of a folder for temporary files that the environment names.
pub struct TemporaryFolder {
    preferred_path: OwnedBytes = OwnedBytes.init(),
    /// `preferred` without links, if it belongs to this user.
    found: OwnedBytes? = null,
    own_checked: bool = false,
    own_folder: OwnFolder? = null,

    static fn create(preferred_in: []const u8): TemporaryFolder {
        return TemporaryFolder{
            preferred_path: OwnedBytes.fromSlice(preferred_in),
            found: findPreferredFolder(preferred_in),
        };
    }

    /// The folder that the environment names, if no other user can put anything in it.
    fn preferred(): ([]const u8)? {
        if (f := _.found) return f.slice();
        return null;
    }

    /// The one that Windows has for this user, whatever the environment says.
    fn ensureOwn(*_) {
        if (!_.own_checked) {
            _.own_folder = findOrMakeOwnFolder(_.preferred_path.slice());
            _.own_checked = true;
        }
    }

    /// `preferred()`, or else the user's own.
    fn ofUser(*_): ([]const u8)? {
        if (p := _.preferred()) return p;
        _.ensureOwn();
        if (own_f := _.own_folder) return own_f.path.slice();
        return null;
    }

    /// `path()`, if no other user can put anything in it and later processes of this user find it again.
    fn lastingPath(*_): ([]const u8)? {
        if (p := _.preferred()) return p;
        _.ensureOwn();
        if (own_f := _.own_folder) {
            if (own_f.is_lasting) return own_f.path.slice();
        }
        return null;
    }

    /// Whether no other user can put anything in `path()`.
    fn belongsToUser(*_): bool {
        return _.ofUser() != null;
    }

    fn path(*_): []const u8 {
        return _.ofUser() ?? _.preferred_path.slice();
    }
}

fn pfGetenvUtf8(name: [*:0]const u16!): OwnedBytes? {
    let cap: usize = 256;
    while (true) {
        let buf = OwnedWide.allocZeroed(cap);
        const written: usize = @intCast(unsafe { GetEnvironmentVariableW(name, buf.ptr, @intCast(cap)) });
        if (written == 0) return null;
        if (written < cap) {
            buf.truncate(written);
            return pfDecodeUtf16(buf.slice());
        }
        cap = written;
    }
}

const SYSTEMROOT_W: [11]u16 = ['S', 'y', 's', 't', 'e', 'm', 'R', 'o', 'o', 't', 0];
const TEMP_W: [5]u16 = ['T', 'E', 'M', 'P', 0];
const KERNEL32_W: [13]u16 = ['k', 'e', 'r', 'n', 'e', 'l', '3', '2', '.', 'd', 'l', 'l', 0];
const GET_TEMP_PATH2_A: [14]u8 = ['G', 'e', 't', 'T', 'e', 'm', 'p', 'P', 'a', 't', 'h', '2', 'W', 0];

fn isTokenRestricted(): bool {
    return unsafe { IsTokenRestricted(pfCurrentProcessToken()) } != 0;
}

/// `GetTempPath2W` has a folder of its own for the system account.
fn queryFolderOfSystem(): OwnedBytes? {
    const mod_handle = unsafe { GetModuleHandleW(@ptrCast(&KERNEL32_W[0])) };
    if (mod_handle == null) return null;
    const raw_proc = unsafe { GetProcAddress(mod_handle, @ptrCast(&GET_TEMP_PATH2_A[0])) };
    if (raw_proc == null) return null;
    const get_folder: GetTempPath2WFn = unsafe { @ptrCast(@alignCast(raw_proc.?)) };
    let buf = OwnedWide.allocZeroed(W_PATH_BUF_CAP);
    const len: usize = @intCast(unsafe { get_folder(@intCast(buf.len()), buf.ptr.?) });
    if (len == 0 || len >= buf.len()) return null;
    return pfDecodeUtf16(buf.slice()[0..len]);
}

fn findPreferredFolder(preferred: []const u8): OwnedBytes? {
    const u = User.current() ?? return null;
    if (!pfIsFullyQualified(preferred)) return null;
    if (folder := Folder.open(preferred)) {
        if (u.aloneCanChange(&folder)
            && u.aloneCanReplaceParentsOf(&folder)
            && (folder.isNamedBy(preferred) || u.aloneCanRedirect(preferred, MAX_LINKS)))
        {
            return if (folder.isNamedBy(preferred)) OwnedBytes.fromSlice(preferred) else folder.path.clone();
        }
    }
    const trimmed = pfWithoutTrailingSep(preferred);
    const parent = pfDirname(trimmed) ?? return null;
    const parent_folder = Folder.open(parent) ?? return null;
    if (!u.aloneCanChange(&parent_folder)
        || !u.aloneCanReplaceParentsOf(&parent_folder)
        || (!parent_folder.isNamedBy(parent) && !u.aloneCanRedirect(parent, MAX_LINKS)))
    {
        return null;
    }
    * = pfMkdir(trimmed);
    const folder = Folder.open(trimmed) ?? return null;
    if (!u.aloneCanChange(&folder)
        || !u.aloneCanReplaceParentsOf(&folder)
        || (!folder.isNamedBy(trimmed) && !u.aloneCanRedirect(trimmed, MAX_LINKS)))
    {
        return null;
    }
    return if (folder.isNamedBy(preferred)) OwnedBytes.fromSlice(preferred) else folder.path.clone();
}

fn findParentForOwnFolder(u: *const User, preferred: []const u8): Folder? {
    if (pfIsFullyQualified(preferred)) {
        if (folder := Folder.openForFolders(preferred)) {
            if (folder.isNamedBy(preferred) || u.aloneCanRedirect(preferred, MAX_LINKS)) {
                return move folder;
            }
        }
    }
    const windows = pfGetenvUtf8(unsafe { @ptrCast(&SYSTEMROOT_W[0]) }) ?? return null;
    const win_temp = pfJoin(windows.slice(), "Temp");
    return Folder.openForFolders(win_temp.slice());
}

fn pfIsContainerTempPath(packages: []const u8, candidate: []const u8): bool {
    if (candidate.len <= packages.len) return false;
    if (!pfEqlIgnoreAsciiCase(candidate[0..packages.len], packages)) return false;
    let rest = candidate[packages.len..candidate.len];
    if (rest.len == 0 || !pfIsSep(rest[0])) return false;
    rest = rest[1..rest.len];
    // Expect `<name>\AC\Temp` with `name != ".."`
    let i: usize = 0;
    while (i < rest.len && !pfIsSep(rest[i])) : (i += 1) {}
    if (i == 0 || i >= rest.len) return false;
    const name = rest[0..i];
    if (name.len == 2 && name[0] == '.' && name[1] == '.') return false;
    const tail = pfWithoutTrailingSep(rest[i + 1 .. rest.len]);
    return pfEqlIgnoreAsciiCase(tail, "AC\\Temp") || pfEqlIgnoreAsciiCase(tail, "AC/Temp");
}

fn findFolderOfContainer(u: *const User): OwnedBytes? {
    const temp = pfGetenvUtf8(unsafe { @ptrCast(&TEMP_W[0]) }) ?? return null;
    const access = READ_CONTROL | FILE_ADD_FILE | FILE_ADD_SUBDIRECTORY;
    const handle = Folder.openFor(access, SHARE_ALL_BUT_DELETION, temp.slice()) ?? return null;
    if (!isPlainFolder(handle.asRaw()) || !u.aloneHas(RIGHTS_TO_CHANGE, handle.asRaw())) {
        return null;
    }
    const prof = user.profileDirectory();
    if (!prof.isOk()) return null;
    const profile = pfDecodeUtf16(prof.path.slice());
    const packages = pfJoin(profile.slice(), "AppData\\Local\\Packages");
    if (pfIsContainerTempPath(packages.slice(), temp.slice())) {
        return temp.clone();
    }
    if (without_links := queryPath(handle.asRaw())) {
        if (pfIsContainerTempPath(packages.slice(), without_links.slice())) {
            return move without_links;
        }
    }
    return null;
}

fn findOwnFolder(u: *const User): OwnedBytes? {
    const is_system = unsafe { IsWellKnownSid(u.sid.asPtr(), LOCAL_SYSTEM) } != 0;
    if (is_system) {
        if (sys_path := queryFolderOfSystem()) {
            if (folder := Folder.open(sys_path.slice())) {
                if (u.aloneCanChange(&folder) && u.aloneCanReplaceParentsOf(&folder)) {
                    return folder.path.clone();
                }
            }
        }
    }
    const prof = user.profileDirectory();
    if (!prof.isOk()) return null;
    const profile = pfDecodeUtf16(prof.path.slice());
    const profile_real = Folder.find(profile.slice()) ?? return null;
    const local_candidate = pfJoin(profile_real.slice(), "AppData\\Local");
    let local_path = Folder.find(local_candidate.slice());
    if (local_path == null) {
        if (opened := Folder.makeAndOpen(local_candidate.slice())) {
            local_path = opened.path.clone();
        }
    }
    const local = local_path ?? return null;
    const temp_path = pfJoin(local.slice(), "Temp");
    if (temp_folder := Folder.makeAndOpen(temp_path.slice())) {
        if (u.aloneCanChange(&temp_folder)) {
            return temp_folder.path.clone();
        }
    }
    const bun_temp = pfJoin(local.slice(), "bun-temp");
    if (priv_dir := u.makePrivate(bun_temp.slice(), FILE_OPEN_IF)) {
        return priv_dir.path.clone();
    }
    return null;
}

fn findOrMakeOwnFolder(preferred: []const u8): OwnFolder? {
    const u = User.current() ?? return null;
    let own_res: OwnedBytes? = null;
    if (u.container != null) {
        own_res = findFolderOfContainer(&u);
    } else if (isTokenRestricted()) {
        return null;
    } else {
        own_res = findOwnFolder(&u);
    }
    if (path := own_res) {
        return OwnFolder{ path: move path, is_lasting: true };
    }
    // An account without a profile.
    const shared = findParentForOwnFolder(&u, preferred) ?? return null;
    let created = u.makeNewIn(&shared) ?? return null;
    return OwnFolder{
        path: created.holdWithChildren(),
        is_lasting: false,
    };
}
