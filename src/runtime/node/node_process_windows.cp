// Source: bun-v1.5.0 src/runtime/node/node_process_windows.rs | Eco: bun-only

//! Windows implementations of what `BunProcess.cpp` gets from libc on POSIX.

/// CPU time usage reported by Windows process/thread info APIs.
@c pub struct CpuUsage {
    user: i64 = 0,
    system: i64 = 0,
}

/// Resource usage counters matching `bun_sys::windows::process_info::ResourceUsage`.
@c pub struct ResourceUsage {
    user_cpu_time: i64 = 0,
    system_cpu_time: i64 = 0,
    max_rss: usize = 0,
    shared_memory_size: usize = 0,
    unshared_data_size: usize = 0,
    unshared_stack_size: usize = 0,
    minor_page_fault: usize = 0,
    major_page_fault: usize = 0,
    swapped_out: usize = 0,
    fs_read: usize = 0,
    fs_write: usize = 0,
    ipc_sent: usize = 0,
    ipc_received: usize = 0,
    signals_count: usize = 0,
    voluntary_context_switches: usize = 0,
    involuntary_context_switches: usize = 0,
}

/// C-ABI slice view matching `bun_core::ffi::FfiSlice`.
@c pub struct FfiSlice {
    ptr: ([*]const u8!)? = null,
    len: usize = 0,
}

pub @c {
    fn Bun__sys__win__cpuUsage(out: *CpuUsage!, out_err: *u32!): bool;
    fn Bun__sys__win__threadCpuUsage(out: *CpuUsage!, out_err: *u32!): bool;
    fn Bun__sys__win__resourceUsage(out: *ResourceUsage!, out_err: *u32!): bool;
    fn Bun__sys__win__errToNodeErrno(win_err: u32): c_int;
    fn Bun__errno__toUv(errno: c_int): c_int;
    fn Bun__sys__selfProcessMemoryUsage(out: *usize!): bool;
    fn Bun__sys__selfProcessPeakMemoryUsage(out: *usize!): bool;
    fn Bun__sys__win__parentProcessId(out: *u32!): bool;
    fn Bun__sys__writeAllToStdio(fd: i32, ptr: ([*]const u8!)?, len: usize): bool;
}

/// Convert a Win32 error code into a libuv negative error code.
fn winErrToUv(win_err: u32): c_int {
    const node_errno = unsafe { Bun__sys__win__errToNodeErrno(win_err) };
    return unsafe { Bun__errno__toUv(node_errno) };
}

fn storeSize(ok: bool, size: usize, out: *usize!): c_int {
    if (!ok) {
        return -1;
    }
    unsafe { out.* = size; }
    return 0;
}

pub export fn Bun__Process__getCpuUsage(usage: *CpuUsage!): c_int {
    let val = CpuUsage{};
    let win_err: u32 = 0;
    const ok = unsafe { Bun__sys__win__cpuUsage(&val, &win_err) };
    if (ok) {
        unsafe { usage.* = val; }
        return 0;
    }
    return winErrToUv(win_err);
}

pub export fn Bun__Process__getThreadCpuUsage(usage: *CpuUsage!): c_int {
    let val = CpuUsage{};
    let win_err: u32 = 0;
    const ok = unsafe { Bun__sys__win__threadCpuUsage(&val, &win_err) };
    if (ok) {
        unsafe { usage.* = val; }
        return 0;
    }
    return winErrToUv(win_err);
}

pub export fn Bun__Process__getResourceUsage(usage: *ResourceUsage!): c_int {
    let val = ResourceUsage{};
    let win_err: u32 = 0;
    const ok = unsafe { Bun__sys__win__resourceUsage(&val, &win_err) };
    if (ok) {
        unsafe { usage.* = val; }
        return 0;
    }
    return winErrToUv(win_err);
}

pub export fn getRSS(rss: *usize!): c_int {
    let size: usize = 0;
    const ok = unsafe { Bun__sys__selfProcessMemoryUsage(&size) };
    return storeSize(ok, size, rss);
}

pub export fn getPeakRSS(peak: *usize!): c_int {
    let size: usize = 0;
    const ok = unsafe { Bun__sys__selfProcessPeakMemoryUsage(&size) };
    return storeSize(ok, size, peak);
}

pub export fn Bun__Process__getParentId(): i32 {
    let pid: u32 = 0;
    const ok = unsafe { Bun__sys__win__parentProcessId(&pid) };
    if (!ok) {
        return -1;
    }
    return @as(i32, @intCast(pid));
}

pub export fn Bun__Process__writeAllToStdio(fd: i32, bytes: FfiSlice): bool {
    return unsafe { Bun__sys__writeAllToStdio(fd, bytes.ptr, bytes.len) };
}
