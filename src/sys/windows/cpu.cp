// Source: bun-v1.5.0 src/sys/windows/cpu.rs | Eco: decouple
//! The logical processors of one processor group.

import cpu_time from "../windows_format/cpu_time.cp";
import wtf16 from "../windows_format/wtf16.cp";

pub type WORD = u16;
pub type DWORD = u32;
pub type ULONG = u32;
pub type NTSTATUS = i32;
pub type LSTATUS = i32;
pub type HANDLE = *!?;
pub type LPCWSTR = ([*:0]const u16!)?;

const SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION: ULONG = 8;
const KEY_QUERY_VALUE: DWORD = 0x01;
const RRF_RT_REG_SZ: DWORD = 0x02;
const RRF_RT_DWORD: DWORD = 0x18;

const REG_VALUE_PROCESSOR_NAME = comptime std.unicode.utf8ToUtf16LeStringLiteral("ProcessorNameString");
const REG_VALUE_MHZ = comptime std.unicode.utf8ToUtf16LeStringLiteral("~MHz");

/// `SYSTEM_INFO` (`sysinfoapi.h`).
@c pub struct SYSTEM_INFO {
    wProcessorArchitecture: WORD = 0,
    wReserved: WORD = 0,
    dwPageSize: DWORD = 0,
    lpMinimumApplicationAddress: *!? = null,
    lpMaximumApplicationAddress: *!? = null,
    dwActiveProcessorMask: usize = 0,
    dwNumberOfProcessors: DWORD = 0,
    dwProcessorType: DWORD = 0,
    dwAllocationGranularity: DWORD = 0,
    wProcessorLevel: WORD = 0,
    wProcessorRevision: WORD = 0,
}

@c {
    fn GetSystemInfo(lpSystemInfo: *SYSTEM_INFO!);
    fn NtQuerySystemInformation(
        SystemInformationClass: ULONG,
        SystemInformation: *!?,
        SystemInformationLength: ULONG,
        ReturnLength: (*ULONG!)?,
    ): NTSTATUS;
    fn RegOpenKeyExW(
        hKey: HANDLE,
        lpSubKey: LPCWSTR,
        ulOptions: DWORD,
        samDesired: DWORD,
        phkResult: *HANDLE!,
    ): LSTATUS;
    fn RegGetValueW(
        hkey: HANDLE,
        lpSubKey: LPCWSTR,
        lpValue: LPCWSTR,
        dwFlags: DWORD,
        pdwType: (*DWORD!)?,
        pvData: *!?,
        pcbData: *DWORD!,
    ): LSTATUS;
    fn RegCloseKey(hKey: HANDLE): LSTATUS;
}

pub fn ntSuccess(status: NTSTATUS): bool {
    return status >= 0;
}

fn hkeyLocalMachine(): HANDLE {
    const addr: usize = if (@sizeOf(usize) == 8)
        ((@as(usize, 0xFFFF_FFFF) << 32) | @as(usize, 0x8000_0002))
    else
        0x8000_0002;
    return unsafe { @ptrFromInt(addr) };
}

/// RAII handle to an open `HKEY_LOCAL_MACHINE` subkey, closed deterministically via `~init()`.
struct RegKey {
    handle: HANDLE = null,

    static fn open(path: [*:0]const u16!): RegKey? {
        let key: HANDLE = null;
        const status = unsafe {
            RegOpenKeyExW(hkeyLocalMachine(), path, 0, KEY_QUERY_VALUE, &key)
        };
        if (status != 0) return null;
        return RegKey{ handle: key };
    }

    fn queryDword(name: [*:0]const u16!): u32? {
        let value: u32 = 0;
        let size: DWORD = @sizeOf(u32);
        const status = unsafe {
            RegGetValueW(_.handle, null, name, RRF_RT_DWORD, null, @ptrCast(&value), &size)
        };
        if (status != 0) return null;
        return value;
    }

    fn queryString(name: [*:0]const u16!): wtf16.OwnedBytes? {
        let wide: [260]u16 = std.mem.zeroes([260]u16);
        let size: DWORD = @sizeOf([260]u16);
        const status = unsafe {
            RegGetValueW(_.handle, null, name, RRF_RT_REG_SZ, null, @ptrCast(&wide[0]), &size)
        };
        if (status != 0) return null;
        return wtf16.decodeUntilNul(wide[0..]);
    }

    ~init() {
        if (_.handle != null) {
            unsafe { * = RegCloseKey(_.handle); }
            _.handle = null;
        }
    }
}

/// Ignores the process affinity mask.
pub fn count(): u32 {
    let info = SYSTEM_INFO{};
    unsafe { GetSystemInfo(&info); }
    return info.dwNumberOfProcessors;
}

pub struct Processor {
    /// WTF-8.
    model: wtf16.OwnedBytes? = null,
    speed_mhz: u32? = null,
    times: cpu_time.ProcessorTimes,
}

/// Owned heap buffer of `ProcessorTicks` with deterministic `~init()` RAII release.
struct ProcessorTicksBuf {
    ptr: ([*]cpu_time.ProcessorTicks!)? = null,
    len_val: usize = 0,

    static fn allocZeroed(n: usize): ProcessorTicksBuf {
        if (n == 0) return ProcessorTicksBuf{};
        let slice = unsafe { std.heap.c_allocator.alloc(cpu_time.ProcessorTicks, n) catch @panic("OOM") };
        let i: usize = 0;
        while (i < n) : (i += 1) {
            slice[i] = cpu_time.ProcessorTicks.default();
        }
        return ProcessorTicksBuf{ ptr: slice.ptr, len_val: n };
    }

    fn byteLen(): ULONG {
        return @intCast(_.len_val * @sizeOf(cpu_time.ProcessorTicks));
    }

    fn at(idx: usize): cpu_time.ProcessorTicks {
        if (p := _.ptr) {
            return unsafe { p[idx] };
        }
        return cpu_time.ProcessorTicks.default();
    }

    ~init() {
        if (p := _.ptr) {
            if (_.len_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.len_val]); }
        }
        _.ptr = null;
        _.len_val = 0;
    }
}

fn openProcessorKey(index: usize): RegKey? {
    let utf8_buf: [80]u8 = undefined;
    let utf16_buf: [80]u16 = undefined;
    const path = std.fmt.bufPrint(
        utf8_buf[0..],
        "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\{d}",
        .{ index },
    ) catch return null;
    const enc = wtf16.encode(path, utf16_buf[0..]);
    if (enc.err != null) return null;
    const zptr: [*:0]const u16! = unsafe { @ptrCast(&utf16_buf[0]) };
    return RegKey.open(zptr);
}

/// Exact-size iterator over logical processors, owning the underlying ticks buffer.
pub struct ProcessorIter {
    ticks: ProcessorTicksBuf,
    index: usize = 0,

    fn len(): usize {
        if (_.index >= _.ticks.len_val) return 0;
        return _.ticks.len_val - _.index;
    }

    fn next(*_): Processor? {
        if (_.index >= _.ticks.len_val) return null;
        const idx = _.index;
        _.index += 1;
        const t = _.ticks.at(idx);
        const key_opt = openProcessorKey(idx);
        let model: wtf16.OwnedBytes? = null;
        let speed_mhz: u32? = null;
        if (key := key_opt) {
            model = key.queryString(REG_VALUE_PROCESSOR_NAME.ptr);
            speed_mhz = key.queryDword(REG_VALUE_MHZ.ptr);
        }
        return Processor{
            model: move model,
            speed_mhz: speed_mhz,
            times: cpu_time.ProcessorTimes.fromTicks(t),
        };
    }
}

/// Yields [`count`] items.
pub fn processors(): ProcessorIter? {
    const n: usize = count();
    let ticks = ProcessorTicksBuf.allocZeroed(n);
    const out_ptr: *!? = if (p := ticks.ptr) unsafe { @ptrCast(p) } else null;
    const status = unsafe {
        NtQuerySystemInformation(
            SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION,
            out_ptr,
            ticks.byteLen(),
            null,
        )
    };
    if (!ntSuccess(status)) return null;
    return ProcessorIter{ ticks: move ticks, index: 0 };
}
