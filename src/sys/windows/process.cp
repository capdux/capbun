// Source: bun-v1.5.0 src/sys/windows/process.rs | Eco: decouple
//! Process creation and termination.

import command_line from "../windows_format/command_line.cp";
import crt_descriptors from "../windows_format/crt_descriptors.cp";
import environment from "../windows_format/environment.cp";
import nt from "./nt.cp";
import pseudo_console from "./pseudo_console.cp";
import crash_dump from "./crash_dump.cp";
import private_folder from "./private_folder.cp";
import process_info from "./process_info.cp";

pub type BOOL = i32;
pub type DWORD = u32;
pub type HANDLE = *!?;
pub type HPCON = pseudo_console.HPCON;
pub type NTSTATUS = nt.NTSTATUS;
pub type LPCWSTR = ([*:0]const u16!)?;
pub type LPWSTR = ([*]u16!)?;

const FALSE: BOOL = 0;
const TRUE: BOOL = 1;

const ERROR_SUCCESS: DWORD = 0;
const ERROR_FILE_NOT_FOUND: DWORD = 2;
const ERROR_PATH_NOT_FOUND: DWORD = 3;
const ERROR_ACCESS_DENIED: DWORD = 5;
const ERROR_NOT_ENOUGH_MEMORY: DWORD = 8;
const ERROR_INVALID_PARAMETER: DWORD = 87;
const ERROR_ENVVAR_NOT_FOUND: DWORD = 203;

const GENERIC_READ: DWORD = 0x8000_0000;
const GENERIC_WRITE: DWORD = 0x4000_0000;
const FILE_EXECUTE: DWORD = 0x0020;
const FILE_READ_ATTRIBUTES: DWORD = 0x0080;
const FILE_SHARE_READ: DWORD = 0x1;
const FILE_SHARE_WRITE: DWORD = 0x2;
const FILE_SHARE_DELETE: DWORD = 0x4;
const OPEN_EXISTING: DWORD = 3;
const FILE_ATTRIBUTE_DIRECTORY: DWORD = 0x0010;
const INVALID_FILE_ATTRIBUTES: DWORD = 0xFFFF_FFFF;

const FILE_TYPE_DISK: DWORD = 1;
const FILE_TYPE_PIPE: DWORD = 3;

const HANDLE_FLAG_INHERIT: DWORD = 0x0000_0001;
const DUPLICATE_SAME_ACCESS: DWORD = 0x0000_0002;

const JOB_OBJECT_EXTENDED_LIMIT_INFORMATION_CLASS: i32 = 9;
const JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE: DWORD = 0x0000_2000;
const JOB_OBJECT_LIMIT_SILENT_BREAKAWAY_OK: DWORD = 0x0000_1000;

const DETACHED_PROCESS: DWORD = 0x8;
const CREATE_NEW_PROCESS_GROUP: DWORD = 0x200;
const CREATE_UNICODE_ENVIRONMENT: DWORD = 0x400;
const EXTENDED_STARTUPINFO_PRESENT: DWORD = 0x0008_0000;
const CREATE_NO_WINDOW: DWORD = 0x0800_0000;
const STARTF_USESHOWWINDOW: DWORD = 0x1;
const STARTF_USESTDHANDLES: DWORD = 0x100;
const SW_HIDE: u16 = 0;
const SW_SHOWDEFAULT: u16 = 10;
const PROC_THREAD_ATTRIBUTE_HANDLE_LIST: usize = 0x2_0002;
const PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE: usize = 0x2_0016;

const WAIT_OBJECT_0: DWORD = 0;
const STILL_ACTIVE: u32 = 259;
const PROCESS_TERMINATE: DWORD = 0x0001;
const SYNCHRONIZE: DWORD = 0x0010_0000;
const STATUS_PROCESS_IS_TERMINATING: NTSTATUS = @bitCast(@as(u32, 0xC000_010A));

const SIGINT: i32 = 2;
const SIGQUIT: i32 = 3;
const SIGKILL: i32 = 9;
const SIGTERM: i32 = 15;
const MAX_SIGNAL: i32 = 28; // SIGWINCH

@c pub struct STARTUPINFOW {
    cb: DWORD = 0,
    lpReserved: LPWSTR = null,
    lpDesktop: LPWSTR = null,
    lpTitle: LPWSTR = null,
    dwX: DWORD = 0,
    dwY: DWORD = 0,
    dwXSize: DWORD = 0,
    dwYSize: DWORD = 0,
    dwXCountChars: DWORD = 0,
    dwYCountChars: DWORD = 0,
    dwFillAttribute: DWORD = 0,
    dwFlags: DWORD = 0,
    wShowWindow: u16 = 0,
    cbReserved2: u16 = 0,
    lpReserved2: ([*]u8!)? = null,
    hStdInput: HANDLE = null,
    hStdOutput: HANDLE = null,
    hStdError: HANDLE = null,
}

@c pub struct STARTUPINFOEXW {
    StartupInfo: STARTUPINFOW = STARTUPINFOW{},
    lpAttributeList: *!? = null,
}

@c pub struct PROCESS_INFORMATION {
    hProcess: HANDLE = null,
    hThread: HANDLE = null,
    dwProcessId: DWORD = 0,
    dwThreadId: DWORD = 0,
}

@c struct JOBOBJECT_BASIC_LIMIT_INFORMATION {
    PerProcessUserTimeLimit: i64 = 0,
    PerJobUserTimeLimit: i64 = 0,
    LimitFlags: DWORD = 0,
    MinimumWorkingSetSize: usize = 0,
    MaximumWorkingSetSize: usize = 0,
    ActiveProcessLimit: DWORD = 0,
    Affinity: usize = 0,
    PriorityClass: DWORD = 0,
    SchedulingClass: DWORD = 0,
}

@c struct JOBOBJECT_EXTENDED_LIMIT_INFORMATION {
    BasicLimitInformation: JOBOBJECT_BASIC_LIMIT_INFORMATION = JOBOBJECT_BASIC_LIMIT_INFORMATION{},
    IoInfo: process_info.IO_COUNTERS = process_info.IO_COUNTERS{},
    ProcessMemoryLimit: usize = 0,
    JobMemoryLimit: usize = 0,
    PeakProcessMemoryUsed: usize = 0,
    PeakJobMemoryUsed: usize = 0,
}

@c {
    fn NeedCurrentDirectoryForExePathW(ExeName: LPCWSTR): BOOL;
    fn RtlGetLastNtStatus(): NTSTATUS;
    fn GetFullPathNameW(lpFileName: LPCWSTR, nBufferLength: DWORD, lpBuffer: LPWSTR, lpFilePart: *LPWSTR!): DWORD;
    fn GetShortPathNameW(lpszLongPath: LPCWSTR, lpszShortPath: LPWSTR, cchBuffer: DWORD): DWORD;
    fn GetCurrentDirectoryW(nBufferLength: DWORD, lpBuffer: LPWSTR): DWORD;
    fn GetEnvironmentVariableW(lpName: LPCWSTR, lpBuffer: LPWSTR, nSize: DWORD): DWORD;
    fn GetFileAttributesW(lpFileName: LPCWSTR): DWORD;
    fn GetSystemDirectoryW(lpBuffer: LPWSTR, uSize: u32): u32;
    fn CreateFileW(
        lpFileName: LPCWSTR,
        dwDesiredAccess: DWORD,
        dwShareMode: DWORD,
        lpSecurityAttributes: *!?,
        dwCreationDisposition: DWORD,
        dwFlagsAndAttributes: DWORD,
        hTemplateFile: HANDLE,
    ): HANDLE;
    fn ReadFile(
        hFile: HANDLE,
        lpBuffer: *!?,
        nNumberOfBytesToRead: DWORD,
        lpNumberOfBytesRead: *DWORD!,
        lpOverlapped: *!?,
    ): BOOL;
    fn CreateJobObjectA(lpJobAttributes: *!?, lpName: ([*:0]const u8!)?): HANDLE;
    fn SetInformationJobObject(
        hJob: HANDLE,
        JobObjectInformationClass: i32,
        lpJobObjectInformation: *!?,
        cbJobObjectInformationLength: DWORD,
    ): BOOL;
    fn AssignProcessToJobObject(hJob: HANDLE, hProcess: HANDLE): BOOL;
    fn GetCurrentProcess(): HANDLE;
    fn SetHandleInformation(hObject: HANDLE, dwMask: DWORD, dwFlags: DWORD): BOOL;
    fn DuplicateHandle(
        hSourceProcessHandle: HANDLE,
        hSourceHandle: HANDLE,
        hTargetProcessHandle: HANDLE,
        lpTargetHandle: *HANDLE!,
        dwDesiredAccess: DWORD,
        bInheritHandle: BOOL,
        dwOptions: DWORD,
    ): BOOL;
    fn GetFileType(hFile: HANDLE): DWORD;
    fn InitializeProcThreadAttributeList(
        lpAttributeList: *!?,
        dwAttributeCount: DWORD,
        dwFlags: DWORD,
        lpSize: *usize!,
    ): BOOL;
    fn UpdateProcThreadAttribute(
        lpAttributeList: *!?,
        dwFlags: DWORD,
        Attribute: usize,
        lpValue: *const void!,
        cbSize: usize,
        lpPreviousValue: *!?,
        lpReturnSize: (*usize!)?,
    ): BOOL;
    fn DeleteProcThreadAttributeList(lpAttributeList: *!?);
    fn CreateProcessW(
        lpApplicationName: LPCWSTR,
        lpCommandLine: LPWSTR,
        lpProcessAttributes: *!?,
        lpThreadAttributes: *!?,
        bInheritHandles: BOOL,
        dwCreationFlags: DWORD,
        lpEnvironment: *!?,
        lpCurrentDirectory: LPCWSTR,
        lpStartupInfo: *STARTUPINFOEXW!,
        lpProcessInformation: *PROCESS_INFORMATION!,
    ): BOOL;
    fn GetExitCodeProcess(hProcess: HANDLE, lpExitCode: *DWORD!): BOOL;
    fn WaitForSingleObject(hHandle: HANDLE, dwMilliseconds: DWORD): DWORD;
    fn TerminateProcess(hProcess: HANDLE, uExitCode: u32): BOOL;
    fn OpenProcess(dwDesiredAccess: DWORD, bInheritHandle: BOOL, dwProcessId: DWORD): HANDLE;
    fn CloseHandle(hObject: HANDLE): BOOL;
    fn GetLastError(): DWORD;
    fn CharUpperW(lpsz: *!?): *!?;
}

pub enum NodeErrno: u16 {
    ok = 0,
    eunknown = 1,
    enoent = 2,
    esrch = 3,
    enomem = 12,
    eacces = 13,
    einval = 22,
    enosys = 38,
}

pub struct Win32Error {
    code: DWORD = 0,

    static fn get(): Win32Error {
        return Win32Error{ code: unsafe { GetLastError() } };
    }

    fn isOk(): bool { return _.code == ERROR_SUCCESS; }

    fn toNodeErrno(): NodeErrno {
        if (_.code == ERROR_SUCCESS) return .ok;
        if (_.code == ERROR_FILE_NOT_FOUND || _.code == ERROR_PATH_NOT_FOUND || _.code == ERROR_ENVVAR_NOT_FOUND) return .enoent;
        if (_.code == ERROR_ACCESS_DENIED) return .eacces;
        if (_.code == ERROR_NOT_ENOUGH_MEMORY) return .enomem;
        if (_.code == ERROR_INVALID_PARAMETER) return .einval;
        return .eunknown;
    }
}

fn prInvalidHandle(): HANDLE {
    return pseudo_console.invalidHandleValue();
}

fn prIsValidHandle(h: HANDLE): bool {
    return h != null && h != prInvalidHandle();
}

/// RAII owner for a Win32 `HANDLE`; closes deterministically in `~init()`.
pub struct OwnedHandle {
    raw: HANDLE = null,

    static fn fromRaw(handle: HANDLE): OwnedHandle? {
        if (!prIsValidHandle(handle)) return null;
        return OwnedHandle{ raw: handle };
    }

    fn asRaw(): HANDLE { return _.raw; }

    fn intoRaw(*_): HANDLE {
        const h = _.raw;
        _.raw = null;
        return h;
    }

    ~init() {
        if (prIsValidHandle(_.raw)) {
            * = unsafe { CloseHandle(_.raw) };
        }
        _.raw = null;
    }
}

fn prMakeInheritable(handle: HANDLE): Win32Error? {
    if (unsafe { SetHandleInformation(handle, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT) } == 0) {
        return Win32Error.get();
    }
    return null;
}

fn prToUpper(unit: u16): u16 {
    const raw: *!? = unsafe { @ptrFromInt(@as(usize, unit)) };
    const upper = unsafe { CharUpperW(raw) };
    return @as(u16, @truncate(unsafe { @intFromPtr(upper) }));
}

fn prResolveFullPath(path: []const u16): command_line.WideBuf? {
    let nul_path = command_line.WideBuf.fromSlice(path);
    nul_path.push(0);
    const src: LPCWSTR = unsafe { @ptrCast(nul_path.ptr) };
    let cap: usize = 260;
    while (true) {
        let out = command_line.WideBuf.withCapacity(cap);
        out.pushRepeat(0, cap);
        let file_part: LPWSTR = null;
        const written: usize = @intCast(unsafe { GetFullPathNameW(src, @intCast(cap), out.ptr, &file_part) });
        if (written == 0) return null;
        if (written < cap) {
            out.truncate(written);
            return move out;
        }
        cap = written;
    }
}

fn prResolveShortPath(full_path: []const u16): command_line.WideBuf? {
    let verb = command_line.addVerbatimPrefix(full_path);
    verb.push(0);
    const src: LPCWSTR = unsafe { @ptrCast(verb.ptr) };
    let cap: usize = 260;
    while (true) {
        let out = command_line.WideBuf.withCapacity(cap);
        out.pushRepeat(0, cap);
        const written: usize = @intCast(unsafe { GetShortPathNameW(src, out.ptr, @intCast(cap)) });
        if (written == 0) return null;
        if (written < cap) {
            out.truncate(written);
            return command_line.stripVerbatimPrefix(out.slice());
        }
        cap = written;
    }
}

fn prCurrentDirectory(): command_line.WideBuf? {
    let cap: usize = 260;
    while (true) {
        let out = command_line.WideBuf.withCapacity(cap);
        out.pushRepeat(0, cap);
        const written: usize = @intCast(unsafe { GetCurrentDirectoryW(@intCast(cap), out.ptr) });
        if (written == 0) return null;
        if (written < cap) {
            out.truncate(written);
            return move out;
        }
        cap = written;
    }
}

fn prReadEnvVar(name: []const u16): environment.WideBuf? {
    let nul_name = environment.WideBuf.fromSlice(name);
    nul_name.push(0);
    const src: LPCWSTR = unsafe { @ptrCast(nul_name.ptr) };
    let cap: usize = 256;
    while (true) {
        let out = environment.WideBuf.withCapacity(cap);
        let i: usize = 0;
        while (i < cap) : (i += 1) {
            out.push(0);
        }
        const written: usize = @intCast(unsafe { GetEnvironmentVariableW(src, out.ptr, @intCast(cap)) });
        if (written == 0) {
            const err = Win32Error.get();
            if (err.code == ERROR_SUCCESS) {
                out.len_val = 0;
                return move out;
            }
            return null;
        } else if (written < cap) {
            out.len_val = written;
            return move out;
        } else {
            cap = written;
        }
    }
}

fn prIsFile(path: *command_line.WideBuf): bool {
    path.push(0);
    const attrs = unsafe { GetFileAttributesW(@ptrCast(path.ptr)) };
    path.truncate(path.len() - 1);
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

/// `CreateProcessW` opens the file for execution, and checks the file header before the extension.
fn prHasDosSignature(path: *command_line.WideBuf, out_err: *Win32Error): bool {
    path.push(0);
    const access = GENERIC_READ | FILE_EXECUTE;
    const share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    const raw = unsafe {
        CreateFileW(@ptrCast(path.ptr), access, share, null, OPEN_EXISTING, 0, null)
    };
    path.truncate(path.len() - 1);
    const file_opt = OwnedHandle.fromRaw(raw);
    if (file_opt == null) {
        out_err.* = Win32Error.get();
        return false;
    }
    const file = file_opt.?;
    let magic: [2]u8 = [0, 0];
    let total: usize = 0;
    while (total < 2) {
        let read_bytes: DWORD = 0;
        const ok = unsafe {
            ReadFile(file.asRaw(), @ptrCast(&magic[total]), @intCast(2 - total), &read_bytes, null)
        };
        if (ok == 0 || read_bytes == 0) {
            out_err.* = Win32Error{};
            return false;
        }
        total += @as(usize, read_bytes);
    }
    out_err.* = Win32Error{};
    return magic[0] == 'M' && magic[1] == 'Z';
}

/// Members are terminated when this process exits. Their children do not become members.
let pr_job_mutex: std.Thread.Mutex = .{};
let pr_job_initialized: bool = false;
let pr_global_job_handle: HANDLE = null;

fn globalJob(): HANDLE {
    pr_job_mutex.lock();
    defer pr_job_mutex.unlock();
    if (!pr_job_initialized) {
        pr_job_initialized = true;
        const job = unsafe { CreateJobObjectA(null, null) };
        if (prIsValidHandle(job)) {
            let info = JOBOBJECT_EXTENDED_LIMIT_INFORMATION{};
            info.BasicLimitInformation.LimitFlags =
                JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_SILENT_BREAKAWAY_OK;
            const ok = unsafe {
                SetInformationJobObject(
                    job,
                    JOB_OBJECT_EXTENDED_LIMIT_INFORMATION_CLASS,
                    @ptrCast(&info),
                    @sizeOf(JOBOBJECT_EXTENDED_LIMIT_INFORMATION),
                )
            };
            if (ok != 0) {
                // The first member fixes the job's position in the job hierarchy.
                * = unsafe { AssignProcessToJobObject(job, GetCurrentProcess()) };
                pr_global_job_handle = job;
            } else {
                * = unsafe { CloseHandle(job) };
            }
        }
    }
    return pr_global_job_handle;
}

/// As the child sees it.
pub enum StreamDirection: u8 {
    Output,
    Input,
}

/// A CRT file descriptor of the child.
pub struct Descriptor {
    handle: OwnedHandle = OwnedHandle{},
    flags: u8 = 0,

    static fn fromPipe(move handle: OwnedHandle, out_err: *Win32Error): Descriptor? {
        if (err := prMakeInheritable(handle.asRaw())) {
            out_err.* = err;
            return null;
        }
        out_err.* = Win32Error{};
        return Descriptor{
            handle: move handle,
            flags: crt_descriptors.FOPEN | crt_descriptors.FPIPE,
        };
    }

    static fn duplicate(handle: HANDLE, out_err: *Win32Error): Descriptor? {
        let dup_raw: HANDLE = null;
        const cur = unsafe { GetCurrentProcess() };
        if (unsafe { DuplicateHandle(cur, handle, cur, &dup_raw, 0, TRUE, DUPLICATE_SAME_ACCESS) } == 0) {
            out_err.* = Win32Error.get();
            return null;
        }
        const owned_opt = OwnedHandle.fromRaw(dup_raw);
        if (owned_opt == null) {
            out_err.* = Win32Error.get();
            return null;
        }
        let owned = owned_opt.?;
        const ft = unsafe { GetFileType(owned.asRaw()) };
        if (ft == 0 && Win32Error.get().code != ERROR_SUCCESS) {
            out_err.* = Win32Error.get();
            return null;
        }
        const flags: u8 = if (ft == FILE_TYPE_DISK)
            crt_descriptors.FOPEN
        else if (ft == FILE_TYPE_PIPE)
            crt_descriptors.FOPEN | crt_descriptors.FPIPE
        else
            crt_descriptors.FOPEN | crt_descriptors.FDEV;
        out_err.* = Win32Error{};
        return Descriptor{ handle: move owned, flags: flags };
    }

    /// Not cached: duplicates of a synchronous handle share one lock.
    static fn openNullDevice(direction: StreamDirection, out_err: *Win32Error): Descriptor? {
        const access: DWORD = if (direction == .Input) GENERIC_READ else GENERIC_WRITE | FILE_READ_ATTRIBUTES;
        const share = FILE_SHARE_READ | FILE_SHARE_WRITE;
        const nul_dev: [8]u16 = ['\\', '\\', '.', '\\', 'N', 'U', 'L', 0];
        const raw = unsafe {
            CreateFileW(@ptrCast(&nul_dev[0]), access, share, null, OPEN_EXISTING, 0, null)
        };
        const owned_opt = OwnedHandle.fromRaw(raw);
        if (owned_opt == null) {
            out_err.* = Win32Error.get();
            return null;
        }
        let owned = owned_opt.?;
        if (err := prMakeInheritable(owned.asRaw())) {
            out_err.* = err;
            return null;
        }
        out_err.* = Win32Error{};
        return Descriptor{
            handle: move owned,
            flags: crt_descriptors.FOPEN | crt_descriptors.FDEV,
        };
    }
}

pub enum ConsoleKind: u8 {
    Shared,
    /// A new console without a window.
    Hidden,
    Pseudo,
}

pub struct Console {
    kind: ConsoleKind = .Shared,
    pseudo: HPCON = null,

    static fn shared(): Console { return Console{ kind: .Shared }; }
    static fn hidden(): Console { return Console{ kind: .Hidden }; }
    static fn fromPseudo(con: *const pseudo_console.PseudoConsole): Console {
        return Console{ kind: .Pseudo, pseudo: con.asRaw() };
    }
}

/// Inheritable handles that the child gets besides its descriptors.
pub enum InheritedHandlesKind: u8 {
    /// The caller tells the child the value.
    Explicit,
    /// For a child that replaces this process, as with `exec`.
    All,
}

pub struct InheritedHandles {
    kind: InheritedHandlesKind = .Explicit,
    explicit_handle: HANDLE = null,

    static fn explicit(handle: HANDLE): InheritedHandles {
        return InheritedHandles{ kind: .Explicit, explicit_handle: handle };
    }
    static fn all(): InheritedHandles {
        return InheritedHandles{ kind: .All };
    }
}

/// The strings are UTF-16 and contain no NUL.
pub struct Invocation {
    file: []const u16,
    /// Includes `argv[0]`.
    arguments: []const []const u16,
    has_verbatim_arguments: bool = false,
    environment_entries: []const []const u16,
    /// `null` is the current directory of this process.
    cwd: ([]const u16)? = null,
}

pub struct Options {
    /// At least three, at most `crt_descriptors.MAX_COUNT`. Ignored with `ConsoleKind.Pseudo`.
    descriptors: []const Descriptor?,
    inherited_handles: InheritedHandles = InheritedHandles.explicit(null),
    console: Console = Console.shared(),
    hide_window: bool = false,
    /// The child has no console and is not terminated when this process exits.
    is_detached: bool = false,
    /// A job to assign the child to.
    job: HANDLE = null,
}

pub struct ChildProcess {
    handle: OwnedHandle = OwnedHandle{},
    pid: u32 = 0,
}

/// RAII wrapper around `PROC_THREAD_ATTRIBUTE_LIST` with deterministic `DeleteProcThreadAttributeList` in `~init()`.
struct ProcThreadAttributeList {
    storage: [16]usize = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    initialized: bool = false,

    static fn create(attribute_count: DWORD, out_err: *Win32Error): ProcThreadAttributeList? {
        let list = ProcThreadAttributeList{};
        let size: usize = @sizeOf([16]usize);
        if (unsafe {
            InitializeProcThreadAttributeList(@ptrCast(&list.storage[0]), attribute_count, 0, &size)
        } == 0) {
            out_err.* = Win32Error.get();
            return null;
        }
        list.initialized = true;
        out_err.* = Win32Error{};
        return move list;
    }

    fn asRawPtr(*_): *!? {
        return unsafe { @ptrCast(&_.storage[0]) };
    }

    fn set(*_, attribute: usize, value: *const void!, size: usize): Win32Error? {
        if (unsafe {
            UpdateProcThreadAttribute(_.asRawPtr(), 0, attribute, value, size, null, null)
        } == 0) {
            return Win32Error.get();
        }
        return null;
    }

    fn setHandles(*_, attribute: usize, handles: []const HANDLE): Win32Error? {
        const bytes = handles.len * @sizeOf(HANDLE);
        return _.set(attribute, unsafe { @ptrCast(handles.ptr) }, bytes);
    }

    ~init() {
        if (_.initialized) {
            unsafe { DeleteProcThreadAttributeList(@ptrCast(&_.storage[0])); }
            _.initialized = false;
        }
    }
}

/// The NUL-terminated string arguments of `CreateProcessW`.
pub struct Command {
    program: command_line.WideBuf = command_line.WideBuf.init(),
    command_line_buf: command_line.WideBuf = command_line.WideBuf.init(),
    cwd: command_line.WideBuf = command_line.WideBuf.init(),
    env_block: environment.WideBuf = environment.WideBuf.init(),
}

pub struct ResolveResult {
    command: Command = Command{},
    errno: NodeErrno = .ok,

    fn isOk(): bool { return _.errno == .ok; }
}

const EMPTY_W: [1]u16 = [0];
const CMD_EXE_SUFFIX_W: [8]u16 = ['\\', 'c', 'm', 'd', '.', 'e', 'x', 'e'];

pub fn resolveCommand(invocation: Invocation): ResolveResult {
    const MAX_PATH: usize = 260;
    let cwd = if (c := invocation.cwd)
        prResolveFullPath(c) ?? return ResolveResult{ errno: Win32Error.get().toNodeErrno() }
    else
        prCurrentDirectory() ?? return ResolveResult{ errno: Win32Error.get().toNodeErrno() };

    // `CreateProcessW` fails unless the directory, a separator and a NUL fit in `MAX_PATH`, even for an inherited directory.
    if (cwd.len() + 2 > MAX_PATH) {
        cwd = prResolveShortPath(cwd.slice()) ?? return ResolveResult{ errno: Win32Error.get().toNodeErrno() };
    }

    let env = environment.build(invocation.environment_entries, &prReadEnvVar, &prToUpper);
    const search = command_line.SearchOptions{
        cwd: cwd.slice(),
        path_env: env.path_env.slice(),
        should_check_cwd: unsafe { NeedCurrentDirectoryForExePathW(@ptrCast(&EMPTY_W[0])) } != 0,
    };
    let program = command_line.findProgram(invocation.file, search, &prIsFile) ?? return ResolveResult{ errno: .enoent };
    const full_path = prResolveFullPath(program.slice()) ?? return ResolveResult{ errno: Win32Error.get().toNodeErrno() };

    let is_batch_file = false;
    if (command_line.isBatchFile(full_path.slice())) {
        let dos_err = Win32Error{};
        const has_dos = prHasDosSignature(&program, &dos_err);
        if (!dos_err.isOk()) return ResolveResult{ errno: dos_err.toNodeErrno() };
        is_batch_file = !has_dos;
    }

    let cmd_buf = command_line.WideBuf.init();
    if (is_batch_file) {
        const prog_slice = program.slice();
        const has_long_pfx = prog_slice.len >= 4 && std.mem.eql(u16, prog_slice[0..4], nt.LONG_PATH_PREFIX[0..4]);
        if (has_long_pfx && !std.mem.eql(u16, full_path.slice(), prog_slice)) {
            return ResolveResult{ errno: .einval };
        }
        program.truncate(0);
        program.pushRepeat(0, MAX_PATH);
        const sys_len: usize = @intCast(unsafe { GetSystemDirectoryW(program.ptr, @intCast(MAX_PATH)) });
        if (sys_len == 0 || sys_len > MAX_PATH) {
            return ResolveResult{ errno: Win32Error.get().toNodeErrno() };
        }
        program.truncate(sys_len);
        program.appendSlice(CMD_EXE_SUFFIX_W[0..8]);
        const rest_args = if (invocation.arguments.len > 1) invocation.arguments[1..invocation.arguments.len] else invocation.arguments[0..0];
        cmd_buf = command_line.buildBatchCommand(full_path.slice(), rest_args, invocation.has_verbatim_arguments) catch return ResolveResult{ errno: .einval };
    } else if (invocation.has_verbatim_arguments) {
        cmd_buf = command_line.joinVerbatim(invocation.arguments);
    } else {
        cmd_buf = command_line.join(invocation.arguments) catch return ResolveResult{ errno: .einval };
    }

    program.push(0);
    cmd_buf.push(0);
    cwd.push(0);
    return ResolveResult{
        command: Command{
            program: move program,
            command_line_buf: move cmd_buf,
            cwd: move cwd,
            env_block: move env.block,
        },
        errno: .ok,
    };
}

pub struct SpawnResult {
    child: ChildProcess = ChildProcess{},
    errno: NodeErrno = .ok,

    fn isOk(): bool { return _.errno == .ok; }
}

pub fn spawn(move command: Command, options: *const Options): SpawnResult {
    if (options.descriptors.len > crt_descriptors.MAX_COUNT) {
        return SpawnResult{ errno: .einval };
    }
    let flags: DWORD = CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT;
    if (options.console.kind == .Hidden) {
        flags |= CREATE_NO_WINDOW;
    }
    if (options.is_detached) {
        flags |= DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP;
    }
    let startup_info = STARTUPINFOEXW{
        StartupInfo: STARTUPINFOW{
            cb: @sizeOf(STARTUPINFOEXW),
            dwFlags: STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW,
            wShowWindow: if (options.hide_window) SW_HIDE else SW_SHOWDEFAULT,
        },
        lpAttributeList: null,
    };

    let handles = private_folder.HandleList.init();
    let should_inherit_all = false;
    let descriptor_block = crt_descriptors.EncodedBlock.init();
    if (options.console.kind != .Pseudo) {
        let std_in: HANDLE = prInvalidHandle();
        let std_out: HANDLE = prInvalidHandle();
        let std_err: HANDLE = prInvalidHandle();
        if (options.descriptors.len > 0) {
            if (d0 := options.descriptors[0]) std_in = d0.handle.asRaw();
        }
        if (options.descriptors.len > 1) {
            if (d1 := options.descriptors[1]) std_out = d1.handle.asRaw();
        }
        if (options.descriptors.len > 2) {
            if (d2 := options.descriptors[2]) std_err = d2.handle.asRaw();
        }
        startup_info.StartupInfo.hStdInput = std_in;
        startup_info.StartupInfo.hStdOutput = std_out;
        startup_info.StartupInfo.hStdError = std_err;

        let crt_entries: [crt_descriptors.MAX_COUNT]crt_descriptors.Descriptor? = undefined;
        let i: usize = 0;
        while (i < options.descriptors.len) : (i += 1) {
            if (d := options.descriptors[i]) {
                const raw = d.handle.asRaw();
                handles.push(raw);
                crt_entries[i] = crt_descriptors.Descriptor{
                    flags: d.flags,
                    handle: unsafe { @intFromPtr(raw) },
                };
            } else {
                crt_entries[i] = null;
            }
        }
        if (options.inherited_handles.kind == .All) {
            should_inherit_all = true;
        } else if (options.inherited_handles.explicit_handle != null) {
            handles.push(options.inherited_handles.explicit_handle);
        }
        const folder_handles = private_folder.handlesForChildren();
        const fh_slice = folder_handles.slice();
        let j: usize = 0;
        while (j < fh_slice.len) : (j += 1) {
            handles.push(fh_slice[j]);
        }
        descriptor_block = crt_descriptors.encode(crt_entries[0..options.descriptors.len]);
        if (!descriptor_block.isEmpty()) {
            startup_info.StartupInfo.lpReserved2 = descriptor_block.ptr;
        }
    }
    startup_info.StartupInfo.cbReserved2 = @intCast(descriptor_block.len());

    let attr_err = Win32Error{};
    let attributes = ProcThreadAttributeList.create(2, &attr_err) ?? return SpawnResult{ errno: attr_err.toNodeErrno() };
    if (!handles.isEmpty() && !should_inherit_all) {
        if (err := attributes.setHandles(PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles.slice())) {
            return SpawnResult{ errno: err.toNodeErrno() };
        }
    }
    if (options.console.kind == .Pseudo) {
        if (err := attributes.set(PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, unsafe { @ptrCast(options.console.pseudo) }, @sizeOf(HPCON))) {
            return SpawnResult{ errno: err.toNodeErrno() };
        }
    }
    startup_info.lpAttributeList = attributes.asRawPtr();

    const g_job: HANDLE = if (!options.is_detached) globalJob() else null;
    let proc_info = PROCESS_INFORMATION{};
    const inherit_flag: BOOL = if (!handles.isEmpty() || should_inherit_all) TRUE else FALSE;
    const created = unsafe {
        CreateProcessW(
            @ptrCast(command.program.ptr),
            command.command_line_buf.ptr,
            null,
            null,
            inherit_flag,
            flags,
            @ptrCast(command.env_block.ptr),
            @ptrCast(command.cwd.ptr),
            &startup_info,
            &proc_info,
        )
    };
    if (created == 0) {
        return SpawnResult{ errno: Win32Error.get().toNodeErrno() };
    }
    if (prIsValidHandle(proc_info.hThread)) {
        * = unsafe { CloseHandle(proc_info.hThread) };
    }
    const child_handle = OwnedHandle.fromRaw(proc_info.hProcess) ?? return SpawnResult{ errno: .eunknown };
    if (options.console.kind == .Pseudo) {
        private_folder.duplicateHandlesForChild(child_handle.asRaw());
    }
    // Not at creation: a packaged app has to join the job that the processes of its package share first.
    if (g_job != null) {
        * = unsafe { AssignProcessToJobObject(g_job, child_handle.asRaw()) };
    }
    if (options.job != null) {
        * = unsafe { AssignProcessToJobObject(options.job, child_handle.asRaw()) };
    }
    return SpawnResult{
        child: ChildProcess{
            handle: move child_handle,
            pid: proc_info.dwProcessId,
        },
        errno: .ok,
    };
}

pub struct ExitCodeResult {
    code: u32 = 0,
    err: Win32Error = Win32Error{},

    fn isOk(): bool { return _.err.isOk(); }
}

pub fn exitCode(process: HANDLE): ExitCodeResult {
    let code: DWORD = 0;
    if (unsafe { GetExitCodeProcess(process, &code) } == 0) {
        return ExitCodeResult{ err: Win32Error.get() };
    }
    return ExitCodeResult{ code: code };
}

fn hasExited(process: HANDLE, out_err: *Win32Error): bool {
    const res = exitCode(process);
    if (!res.isOk()) {
        out_err.* = res.err;
        return false;
    }
    out_err.* = Win32Error{};
    return res.code != STILL_ACTIVE || unsafe { WaitForSingleObject(process, 0) } == WAIT_OBJECT_0;
}

/// Node.js semantics: signal 0 only checks that the process is running.
pub fn kill(process: HANDLE, signal: i32): NodeErrno {
    if (signal == SIGQUIT) {
        * = crash_dump.writeIfEnabled(process);
    }
    if (signal == 0) {
        let err = Win32Error{};
        const exited = hasExited(process, &err);
        if (!err.isOk()) return err.toNodeErrno();
        return if (exited) .esrch else .ok;
    }
    if (signal == SIGINT || signal == SIGQUIT || signal == SIGKILL || signal == SIGTERM) {
        if (unsafe { TerminateProcess(process, 1) } != 0) {
            return .ok;
        }
        const err = Win32Error.get();
        if (err.code == ERROR_ACCESS_DENIED) {
            const nt_status = unsafe { RtlGetLastNtStatus() };
            let check_err = Win32Error{};
            const exited = hasExited(process, &check_err);
            if (nt_status == STATUS_PROCESS_IS_TERMINATING || (check_err.isOk() && exited)) {
                return .esrch;
            }
        }
        return err.toNodeErrno();
    }
    if (signal >= 1 && signal <= MAX_SIGNAL) {
        return .enosys;
    }
    return .einval;
}

/// `pid` 0 is the current process.
pub fn killPid(pid: u32, signal: i32): NodeErrno {
    if (pid == 0) {
        return kill(unsafe { GetCurrentProcess() }, signal);
    }
    const access = PROCESS_TERMINATE | process_info.PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE;
    const raw = unsafe { OpenProcess(access, FALSE, pid) };
    const handle_opt = OwnedHandle.fromRaw(raw);
    if (handle_opt == null) {
        const err = Win32Error.get();
        return if (err.code == ERROR_INVALID_PARAMETER) .esrch else err.toNodeErrno();
    }
    const handle = handle_opt.?;
    return kill(handle.asRaw(), signal);
}

/// Returns 0, or the negative `err.errno` value that Node.js reports.
export fn Bun__killProcess(pid: i32, signal: i32): i32 {
    const res = killPid(@as(u32, @bitCast(pid)), signal);
    if (res == .ok) return 0;
    return -@as(i32, @intFromEnum(res));
}
