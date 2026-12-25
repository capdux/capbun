// Source: bun-v1.5.0 src/sys/windows/process_info.rs | Eco: decouple
//! Process resource usage and priority.

import cpu_time from "../windows_format/cpu_time.cp";
import priority_class from "../windows_format/priority_class.cp";

pub type BOOL = i32;
pub type DWORD = u32;
pub type HANDLE = *!?;

const FALSE: BOOL = 0;
pub const PROCESS_QUERY_LIMITED_INFORMATION: DWORD = 0x1000;
const PROCESS_SET_INFORMATION: DWORD = 0x0200;

const ERROR_SUCCESS: DWORD = 0;
const ERROR_ACCESS_DENIED: DWORD = 5;
const ERROR_NOT_ENOUGH_MEMORY: DWORD = 8;
const ERROR_INVALID_PARAMETER: DWORD = 87;

@c pub struct FILETIME {
    dwLowDateTime: DWORD = 0,
    dwHighDateTime: DWORD = 0,
}

@c pub struct IO_COUNTERS {
    ReadOperationCount: u64 = 0,
    WriteOperationCount: u64 = 0,
    OtherOperationCount: u64 = 0,
    ReadTransferCount: u64 = 0,
    WriteTransferCount: u64 = 0,
    OtherTransferCount: u64 = 0,
}

@c pub struct PROCESS_MEMORY_COUNTERS {
    cb: DWORD = 0,
    PageFaultCount: DWORD = 0,
    PeakWorkingSetSize: usize = 0,
    WorkingSetSize: usize = 0,
    QuotaPeakPagedPoolUsage: usize = 0,
    QuotaPagedPoolUsage: usize = 0,
    QuotaPeakNonPagedPoolUsage: usize = 0,
    QuotaNonPagedPoolUsage: usize = 0,
    PagefileUsage: usize = 0,
    PeakPagefileUsage: usize = 0,
}

@c {
    fn GetCurrentProcess(): HANDLE;
    fn GetCurrentThread(): HANDLE;
    fn GetProcessTimes(
        hProcess: HANDLE,
        lpCreationTime: *FILETIME!,
        lpExitTime: *FILETIME!,
        lpKernelTime: *FILETIME!,
        lpUserTime: *FILETIME!,
    ): BOOL;
    /// A `FILETIME` has the byte layout of a little-endian `u64`.
    fn GetThreadTimes(
        hThread: HANDLE,
        lpCreationTime: *u64!,
        lpExitTime: *u64!,
        lpKernelTime: *u64!,
        lpUserTime: *u64!,
    ): BOOL;
    fn GetProcessIoCounters(hProcess: HANDLE, lpIoCounters: *IO_COUNTERS!): BOOL;
    fn K32GetProcessMemoryInfo(
        hProcess: HANDLE,
        ppsmemCounters: *PROCESS_MEMORY_COUNTERS!,
        cb: DWORD,
    ): BOOL;
    fn OpenProcess(dwDesiredAccess: DWORD, bInheritHandle: BOOL, dwProcessId: DWORD): HANDLE;
    fn CloseHandle(hObject: HANDLE): BOOL;
    fn GetPriorityClass(hProcess: HANDLE): DWORD;
    fn SetPriorityClass(hProcess: HANDLE, dwPriorityClass: DWORD): BOOL;
    fn GetLastError(): DWORD;
}

pub enum NodeErrno: u16 {
    ok = 0,
    eunknown = 1,
    esrch = 3,
    enomem = 12,
    eacces = 13,
    einval = 22,
}

pub struct Win32Error {
    code: DWORD = 0,

    static fn get(): Win32Error {
        return Win32Error{ code: unsafe { GetLastError() } };
    }

    fn isOk(): bool {
        return _.code == ERROR_SUCCESS;
    }

    fn toNodeErrno(): NodeErrno {
        if (_.code == ERROR_SUCCESS) return .ok;
        if (_.code == ERROR_ACCESS_DENIED) return .eacces;
        if (_.code == ERROR_NOT_ENOUGH_MEMORY) return .enomem;
        if (_.code == ERROR_INVALID_PARAMETER) return .einval;
        return .eunknown;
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

fn filetimeToTicks(t: FILETIME): u64 {
    return (@as(u64, t.dwHighDateTime) << 32) | @as(u64, t.dwLowDateTime);
}

fn queryProcessMemoryInfo(process: HANDLE, out: *PROCESS_MEMORY_COUNTERS): Win32Error? {
    const cb: DWORD = @sizeOf(PROCESS_MEMORY_COUNTERS);
    out.cb = cb;
    if (unsafe { K32GetProcessMemoryInfo(process, out, cb) } == 0) {
        return Win32Error.get();
    }
    return null;
}

pub struct CpuUsageResult {
    usage: cpu_time.CpuUsage = cpu_time.CpuUsage{ user: 0, system: 0 },
    err: Win32Error = Win32Error{},

    fn isOk(): bool { return _.err.isOk(); }
}

/// Summed over all threads of the current process.
pub fn cpuUsage(): CpuUsageResult {
    let creation = FILETIME{};
    let exit = FILETIME{};
    let kernel = FILETIME{};
    let user = FILETIME{};
    if (unsafe { GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user) } == 0) {
        return CpuUsageResult{ err: Win32Error.get() };
    }
    return CpuUsageResult{
        usage: cpu_time.CpuUsage.fromTicks(filetimeToTicks(user), filetimeToTicks(kernel)),
    };
}

pub fn threadCpuUsage(): CpuUsageResult {
    let creation: u64 = 0;
    let exit: u64 = 0;
    let kernel: u64 = 0;
    let user: u64 = 0;
    if (unsafe { GetThreadTimes(GetCurrentThread(), &creation, &exit, &kernel, &user) } == 0) {
        return CpuUsageResult{ err: Win32Error.get() };
    }
    return CpuUsageResult{
        usage: cpu_time.CpuUsage.fromTicks(user, kernel),
    };
}

/// What `process.memoryUsage().rss` reports, in bytes.
pub fn selfProcessMemoryUsage(): usize? {
    let memory = PROCESS_MEMORY_COUNTERS{};
    if (queryProcessMemoryInfo(unsafe { GetCurrentProcess() }, &memory) != null) return null;
    return memory.WorkingSetSize;
}

/// High-water mark of `selfProcessMemoryUsage`, in bytes.
pub fn selfProcessPeakMemoryUsage(): usize? {
    let memory = PROCESS_MEMORY_COUNTERS{};
    if (queryProcessMemoryInfo(unsafe { GetCurrentProcess() }, &memory) != null) return null;
    return memory.PeakWorkingSetSize;
}

@c pub struct ResourceUsage {
    cpu: cpu_time.CpuUsage = cpu_time.CpuUsage{ user: 0, system: 0 },
    peak_working_set_bytes: u64 = 0,
    page_fault_count: u64 = 0,
    read_operation_count: u64 = 0,
    write_operation_count: u64 = 0,
}

@assertLayout(ResourceUsage, 48);

pub struct ResourceUsageResult {
    usage: ResourceUsage = ResourceUsage{},
    err: Win32Error = Win32Error{},

    fn isOk(): bool { return _.err.isOk(); }
}

pub fn resourceUsage(): ResourceUsageResult {
    const cpu_res = cpuUsage();
    if (!cpu_res.isOk()) return ResourceUsageResult{ err: cpu_res.err };

    const proc = unsafe { GetCurrentProcess() };
    let memory = PROCESS_MEMORY_COUNTERS{};
    if (err := queryProcessMemoryInfo(proc, &memory)) {
        return ResourceUsageResult{ err: err };
    }

    let io = IO_COUNTERS{};
    if (unsafe { GetProcessIoCounters(proc, &io) } == 0) {
        return ResourceUsageResult{ err: Win32Error.get() };
    }

    return ResourceUsageResult{
        usage: ResourceUsage{
            cpu: cpu_res.usage,
            peak_working_set_bytes: @as(u64, memory.PeakWorkingSetSize),
            page_fault_count: @as(u64, memory.PageFaultCount),
            read_operation_count: io.ReadOperationCount,
            write_operation_count: io.WriteOperationCount,
        },
    };
}

pub struct PriorityResult {
    nice: i32 = 0,
    errno: NodeErrno = .ok,

    fn isOk(): bool { return _.errno == .ok; }
}

fn openProcessErrno(access: DWORD, pid: DWORD, out_errno: *NodeErrno): OwnedHandle? {
    const raw = unsafe { OpenProcess(access, FALSE, pid) };
    if (h := OwnedHandle.fromRaw(raw)) {
        out_errno.* = .ok;
        return move h;
    }
    const err = Win32Error.get();
    out_errno.* = if (err.code == ERROR_INVALID_PARAMETER) .esrch else err.toNodeErrno();
    return null;
}

fn queryPriorityOnHandle(process: HANDLE): PriorityResult {
    const cls = unsafe { GetPriorityClass(process) };
    if (cls == 0) {
        return PriorityResult{ errno: Win32Error.get().toNodeErrno() };
    }
    return PriorityResult{ nice: priority_class.classToNice(cls) };
}

pub fn priority(pid: DWORD): PriorityResult {
    if (pid == 0) {
        return queryPriorityOnHandle(unsafe { GetCurrentProcess() });
    }
    let errno: NodeErrno = .ok;
    const process = openProcessErrno(PROCESS_QUERY_LIMITED_INFORMATION, pid, &errno) ?? return PriorityResult{ errno: errno };
    return queryPriorityOnHandle(process.asRaw());
}

pub fn setPriority(pid: DWORD, nice: i32): NodeErrno {
    const cls = priority_class.niceToClass(nice) ?? return .einval;
    if (pid == 0) {
        if (unsafe { SetPriorityClass(GetCurrentProcess(), cls) } == 0) {
            return Win32Error.get().toNodeErrno();
        }
        return .ok;
    }
    let errno: NodeErrno = .ok;
    const process = openProcessErrno(PROCESS_SET_INFORMATION, pid, &errno) ?? return errno;
    if (unsafe { SetPriorityClass(process.asRaw(), cls) } == 0) {
        return Win32Error.get().toNodeErrno();
    }
    return .ok;
}
