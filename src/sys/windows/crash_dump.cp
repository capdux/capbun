// Source: bun-v1.5.0 src/sys/windows/crash_dump.rs | Eco: decouple
//! https://learn.microsoft.com/en-us/windows/win32/wer/collecting-user-mode-dumps

import registry from "./registry.cp";

pub type BOOL = i32;
pub type DWORD = u32;
pub type HANDLE = *!?;
pub type HRESULT = i32;
pub type NTSTATUS = i32;
pub type LPCWSTR = ([*:0]const u16!)?;
pub type LPCSTR = ([*:0]const u8!)?;

const GENERIC_WRITE: DWORD = 0x4000_0000;
const DELETE: DWORD = 0x0001_0000;
const CREATE_NEW: DWORD = 1;
const LOAD_LIBRARY_SEARCH_SYSTEM32: DWORD = 0x0800;
const FILE_DISPOSITION_INFORMATION_CLASS: DWORD = 13;

const WITH_FULL_MEMORY: u32 = 0x0000_0002;
const IGNORE_INACCESSIBLE_MEMORY: u32 = 0x0002_0000;
const WITH_AVX_XSTATE_CONTEXT: u32 = 0x0020_0000;

@c pub struct IO_STATUS_BLOCK {
    status_or_pointer: usize = 0,
    information: usize = 0,
}

@c pub struct FILE_DISPOSITION_INFORMATION {
    DeleteFile: u8 = 0,
}

@c {
    fn GetProcessId(Process: HANDLE): DWORD;
    fn K32GetModuleBaseNameW(hProcess: HANDLE, hModule: HANDLE, lpBaseName: [*]u16!, nSize: DWORD): DWORD;
    fn CoTaskMemFree(pv: *!?);
    fn LoadLibraryExW(lpLibFileName: LPCWSTR, hFile: HANDLE, dwFlags: DWORD): HANDLE;
    fn GetProcAddress(hModule: HANDLE, lpProcName: LPCSTR): *!?;
    fn CreateDirectoryW(lpPathName: LPCWSTR, lpSecurityAttributes: *!?): BOOL;
    fn CreateFileW(
        lpFileName: LPCWSTR,
        dwDesiredAccess: DWORD,
        dwShareMode: DWORD,
        lpSecurityAttributes: *!?,
        dwCreationDisposition: DWORD,
        dwFlagsAndAttributes: DWORD,
        hTemplateFile: HANDLE,
    ): HANDLE;
    fn CloseHandle(hObject: HANDLE): BOOL;
    fn GetLastError(): DWORD;
    fn NtSetInformationFile(
        FileHandle: HANDLE,
        IoStatusBlock: *IO_STATUS_BLOCK!,
        FileInformation: *!?,
        Length: DWORD,
        FileInformationClass: DWORD,
    ): NTSTATUS;
}

pub struct Win32Error {
    code: DWORD = 0,

    static fn get(): Win32Error {
        return Win32Error{ code: unsafe { GetLastError() } };
    }
}

fn invalidHandleValue(): HANDLE {
    return unsafe { @ptrFromInt(@as(usize, @bitCast(@as(isize, -1)))) };
}

fn isValidHandle(h: HANDLE): bool {
    return h != null && h != invalidHandleValue();
}

/// RAII owner for a Win32 `HANDLE`; closes deterministically in `~init()`.
struct OwnedHandle {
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

/// RAII guard for COM task allocator memory freed via `CoTaskMemFree`.
struct CoTaskMemWide {
    ptr: ([*:0]u16!)? = null,

    ~init() {
        if (p := _.ptr) {
            unsafe { CoTaskMemFree(@ptrCast(p)); }
            _.ptr = null;
        }
    }
}

type SHGetKnownFolderPathFn = *const fn (*const [4]u32!, DWORD, HANDLE, *(([*:0]u16!)?)!) callconv(.c) HRESULT;
type MiniDumpWriteDumpFn = *const fn (HANDLE, DWORD, HANDLE, u32, usize, usize, usize) callconv(.c) BOOL;

fn loadExportPtr(module_name: [*:0]const u16!, proc_name: [*:0]const u8!): *!? {
    // SAFETY: `module_name` and `proc_name` are NUL-terminated; the module reference is kept for process lifetime.
    unsafe {
        const mod_h = LoadLibraryExW(module_name, null, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (mod_h == null) return null;
        return GetProcAddress(mod_h, proc_name);
    }
}

fn queryImageName(process: HANDLE): registry.OwnedWide? {
    let name: [260]u16 = [0; 260];
    // SAFETY: `name` is writable for the length passed.
    const len: usize = @intCast(unsafe {
        K32GetModuleBaseNameW(process, null, &name[0], @intCast(name.len))
    });
    if (len == 0 || len > name.len) return null;
    return registry.OwnedWide.fromSlice(name[0..len]);
}

const SHELL32_DLL_W: [12]u16 = ['s', 'h', 'e', 'l', 'l', '3', '2', '.', 'd', 'l', 'l', 0];
const FOLDERID_LOCAL_APP_DATA: [4]u32 = [0xF1B3_2785, 0x4FCF_6FBA, 0x8E7B_559D, 0x9170_157F];

/// Where Windows keeps the files of the user's that belong to this machine.
fn queryLocalAppData(): registry.OwnedWide? {
    const raw_fn = loadExportPtr(unsafe { @ptrCast(&SHELL32_DLL_W[0]) }, "SHGetKnownFolderPath") ?? return null;
    const get_folder: SHGetKnownFolderPathFn = unsafe { @ptrCast(@alignCast(raw_fn)) };
    let guard = CoTaskMemWide{};
    const result = unsafe { get_folder(&FOLDERID_LOCAL_APP_DATA, 0, null, &guard.ptr) };
    if (result != 0) return null;
    const p = guard.ptr ?? return null;
    let len: usize = 0;
    while (unsafe { p[len] } != 0) : (len += 1) {}
    return registry.OwnedWide.fromSlice(unsafe { p[0..len] });
}

fn queryDefaultFolder(): registry.OwnedWide? {
    let folder = queryLocalAppData() ?? return null;
    folder.extendAscii("\\CrashDumps");
    return move folder;
}

const LOCAL_DUMPS_KEY_W: [62]u16 = [
    'S', 'O', 'F', 'T', 'W', 'A', 'R', 'E', '\\',
    'M', 'i', 'c', 'r', 'o', 's', 'o', 'f', 't', '\\',
    'W', 'i', 'n', 'd', 'o', 'w', 's', '\\',
    'W', 'i', 'n', 'd', 'o', 'w', 's', ' ', 'E', 'r', 'r', 'o', 'r', ' ',
    'R', 'e', 'p', 'o', 'r', 't', 'i', 'n', 'g', '\\',
    'L', 'o', 'c', 'a', 'l', 'D', 'u', 'm', 'p', 's', 0,
];
const DUMP_FOLDER_VAL_W: [11]u16 = ['D', 'u', 'm', 'p', 'F', 'o', 'l', 'd', 'e', 'r', 0];
const DBGHELP_DLL_W: [12]u16 = ['d', 'b', 'g', 'h', 'e', 'l', 'p', '.', 'd', 'l', 'l', 0];

fn appendU32Decimal(out: *registry.OwnedWide, value: u32) {
    let digits: [10]u8 = [0; 10];
    let count: usize = 0;
    let v = value;
    if (v == 0) {
        out.push('0');
        return;
    }
    while (v > 0) {
        digits[count] = @as(u8, @intCast(v % 10)) + '0';
        v /= 10;
        count += 1;
    }
    while (count > 0) {
        count -= 1;
        out.push(digits[count]);
    }
}

/// `null` unless local dumps are enabled and the handle allows reading the memory of the process.
fn prepareDumpPath(process: HANDLE): registry.OwnedWide? {
    const key = registry.Key.open(unsafe { @ptrCast(&LOCAL_DUMPS_KEY_W[0]) }) ?? return null;
    const image_name = queryImageName(process) ?? return null;
    let path_opt = key.queryWideString(unsafe { @ptrCast(&DUMP_FOLDER_VAL_W[0]) });
    if (path_opt == null) {
        path_opt = queryDefaultFolder();
    }
    let path = path_opt ?? return null;
    path.push(0);
    if (dir_ptr := path.asNullTerminatedPtr()) {
        * = unsafe { CreateDirectoryW(dir_ptr, null) };
    }
    * = path.pop();
    path.push('\\');
    path.extendSlice(image_name.slice());
    path.push('.');
    appendU32Decimal(&path, unsafe { GetProcessId(process) });
    path.extendAscii(".dmp");
    path.push(0);
    return move path;
}

/// DbgHelp is single-threaded.
let dbghelp_lock: std.Thread.Mutex = .{};

pub fn writeIfEnabled(process: HANDLE): Win32Error? {
    const path = prepareDumpPath(process) ?? return null;
    const raw_fn = loadExportPtr(unsafe { @ptrCast(&DBGHELP_DLL_W[0]) }, "MiniDumpWriteDump") ?? return Win32Error.get();
    const write_dump: MiniDumpWriteDumpFn = unsafe { @ptrCast(@alignCast(raw_fn)) };
    const path_ptr = path.asNullTerminatedPtr() ?? return Win32Error.get();
    const file = OwnedHandle.fromRaw(unsafe {
        CreateFileW(path_ptr, GENERIC_WRITE | DELETE, 0, null, CREATE_NEW, 0, null)
    }) ?? return Win32Error.get();
    const kind = WITH_FULL_MEMORY | IGNORE_INACCESSIBLE_MEMORY | WITH_AVX_XSTATE_CONTEXT;

    dbghelp_lock.lock();
    defer dbghelp_lock.unlock();

    const pid = unsafe { GetProcessId(process) };
    const ok = unsafe { write_dump(process, pid, file.asRaw(), kind, 0, 0, 0) };
    if (ok == 0) {
        const err = Win32Error.get();
        let iosb = IO_STATUS_BLOCK{};
        let info = FILE_DISPOSITION_INFORMATION{ DeleteFile: 1 };
        * = unsafe {
            NtSetInformationFile(
                file.asRaw(),
                &iosb,
                @ptrCast(&info),
                @sizeOf(FILE_DISPOSITION_INFORMATION),
                FILE_DISPOSITION_INFORMATION_CLASS,
            )
        };
        return err;
    }
    return null;
}
